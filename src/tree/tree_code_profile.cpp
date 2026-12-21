#include "tree_code_profile.h"

#include <ctype.h>
#include <fstream>
#include <stdlib.h>
#include <string.h>

namespace n_tree {

	static std::string profile_trim(const std::string &s)
	{
		size_t b = 0;
		size_t e = s.size();
		while (b < e && isspace((unsigned char)s[b])) ++b;
		while (e > b && isspace((unsigned char)s[e - 1])) --e;
		return s.substr(b, e - b);
	}

	static std::vector<std::string> profile_split_list(const std::string &value)
	{
		std::vector<std::string> out;
		size_t start = 0;
		size_t i;

		for (i = 0; i <= value.size(); ++i)
		{
			if (i == value.size() || value[i] == ',')
			{
				std::string one = profile_trim(value.substr(start, i - start));
				if (!one.empty()) out.push_back(one);
				start = i + 1;
			}
		}
		return out;
	}

	static void profile_add_words(std::vector<std::string> &dst, std::set<std::string> &set,
		std::set<std::string> &keywords, const std::vector<std::string> &words)
	{
		for (size_t i = 0; i < words.size(); ++i)
		{
			if (set.count(words[i]) == 0)
			{
				set.insert(words[i]);
				dst.push_back(words[i]);
				keywords.insert(words[i]);
			}
		}
	}

	CtreeCodeProfile::CtreeCodeProfile()
		: family("brace"), semicolon_statements(false), name_first(false), preprocessor(false),
		brace_blocks(true), hash_comment(false), slash_comment(false), star_comment(false),
		dash_comment(false), percent_comment(false), ruby_begin_comment(false),
		double_string(false), single_string(false), backtick_string(false), triple_string(false),
		lua_long_string(false), objc_at_string(false)
	{
	}

	void CtreeCodeProfile::finalize()
	{
		std::set<std::string> all;
		all.insert(keywords.begin(), keywords.end());
		profile_add_words(this->class_words, this->class_set, this->keywords, this->class_words);
		profile_add_words(this->function_words, this->function_set, this->keywords, this->function_words);
		profile_add_words(this->control_words, this->control_set, this->keywords, this->control_words);
		profile_add_words(this->import_words, this->import_set, this->keywords, this->import_words);
		profile_add_words(this->modifier_words, this->modifier_set, this->keywords, this->modifier_words);
		profile_add_words(this->type_words, this->type_set, this->keywords, this->type_words);
		profile_add_words(this->literal_words, this->literal_set, this->keywords, this->literal_words);
		for (std::set<std::string>::const_iterator it = all.begin(); it != all.end(); ++it) this->keywords.insert(*it);
		for (std::map<std::string, std::string>::const_iterator it = this->block_pairs.begin(); it != this->block_pairs.end(); ++it)
		{
			this->keywords.insert(it->first);
			this->keywords.insert(it->second);
		}
		for (std::set<std::string>::const_iterator it = this->branch_words.begin(); it != this->branch_words.end(); ++it)
			this->keywords.insert(*it);
		this->brace_blocks = (this->family == "brace" || this->family == "objc" || this->family == "shell");
	}

	bool CtreeCodeProfile::is_class_word(const std::string &word) const { return this->class_set.count(word) != 0; }
	bool CtreeCodeProfile::is_function_word(const std::string &word) const { return this->function_set.count(word) != 0; }
	bool CtreeCodeProfile::is_control_word(const std::string &word) const { return this->control_set.count(word) != 0; }
	bool CtreeCodeProfile::is_import_word(const std::string &word) const { return this->import_set.count(word) != 0; }
	bool CtreeCodeProfile::is_modifier_word(const std::string &word) const { return this->modifier_set.count(word) != 0; }
	bool CtreeCodeProfile::is_type_word(const std::string &word) const { return this->type_set.count(word) != 0; }
	bool CtreeCodeProfile::is_literal_word(const std::string &word) const { return this->literal_set.count(word) != 0; }
	bool CtreeCodeProfile::is_keyword(const std::string &word) const { return this->keywords.count(word) != 0; }

	CtreeCodeProfiles::CtreeCodeProfiles()
		: loaded(false)
	{
	}

	CtreeCodeProfile CtreeCodeProfiles::generic_profile()
	{
		CtreeCodeProfile p;
		p.code = "generic";
		p.name = "Generic";
		p.family = "brace";
		p.semicolon_statements = false;
		p.brace_blocks = true;
		p.slash_comment = true;
		p.hash_comment = true;
		p.star_comment = true;
		p.dash_comment = true;
		p.percent_comment = true;
		p.double_string = true;
		p.single_string = true;
		p.backtick_string = true;
		p.triple_string = true;
		p.finalize();
		return p;
	}

	static bool profile_getline(std::ifstream &in, std::string &line)
	{
		if (!std::getline(in, line)) return false;
		if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
		if (line.size() >= 3 && (unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB &&
			(unsigned char)line[2] == 0xBF) line.erase(0, 3);
		return true;
	}

	int CtreeCodeProfiles::load_keyword_sidecar(const std::string &profile_path, CtreeCodeProfile &profile)
	{
		std::vector<std::string> candidates;
		const char *env;
		size_t slash = profile_path.find_last_of("/\\");
		std::string dir = (slash == std::string::npos) ? std::string(".") : profile_path.substr(0, slash);

		env = getenv("IWANT_TREE_KEYWORDS");
		if (env && *env) candidates.push_back(std::string(env));
		candidates.push_back(dir + "/../../interpret/knowledge/" + profile.code + ".kdb");
		candidates.push_back("ai/interpret/knowledge/" + profile.code + ".kdb");
		candidates.push_back("../../ai/interpret/knowledge/" + profile.code + ".kdb");
		for (size_t c = 0; c < candidates.size(); ++c)
		{
			std::ifstream in(candidates[c].c_str());
			std::string line;
			if (!in.is_open()) continue;
			while (profile_getline(in, line))
			{
				line = profile_trim(line);
				if (line.empty() || line[0] == '#') continue;
				if (line.compare(0, 8, "keyword ") == 0)
				{
					std::string word = profile_trim(line.substr(8));
					if (!word.empty()) profile.keywords.insert(word);
				}
			}
			in.close();
			return 0;
		}
		return -1;
	}

	int CtreeCodeProfiles::load_file(const std::string &path)
	{
		std::ifstream in(path.c_str());
		std::string line;
		CtreeCodeProfile *cur = nullptr;
		std::vector<CtreeCodeProfile> parsed;

		this->list.clear();
		this->loaded_path.clear();
		this->error.clear();
		this->loaded = false;
		if (!in.is_open())
		{
			this->error = "cannot open tree language profiles: " + path;
			return -1;
		}
		while (profile_getline(in, line))
		{
			std::string t = profile_trim(line);
			size_t sp;
			std::string key;
			std::string value;

			if (t.empty() || t[0] == '#') continue;
			sp = t.find_first_of(" \t");
			if (sp == std::string::npos) { key = t; value.clear(); }
			else
			{
				key = t.substr(0, sp);
				value = profile_trim(t.substr(sp + 1));
			}
			if (key == "language")
			{
				if (value.empty())
				{
					this->error = "empty language code at line in " + path;
					return -1;
				}
				parsed.push_back(CtreeCodeProfile());
				cur = &parsed.back();
				cur->code = value;
				continue;
			}
			if (cur == nullptr)
			{
				this->error = "profile property before language block: " + key;
				return -1;
			}
			if (key == "name") cur->name = value;
			else if (key == "family") cur->family = value;
			else if (key == "aliases") cur->aliases = profile_split_list(value);
			else if (key == "extensions") cur->extensions = profile_split_list(value);
			else if (key == "semicolon") cur->semicolon_statements = (value == "1" || value == "true");
			else if (key == "name_first") cur->name_first = (value == "1" || value == "true");
			else if (key == "preprocessor") cur->preprocessor = (value == "1" || value == "true");
			else if (key == "comments")
			{
				std::vector<std::string> v = profile_split_list(value);
				for (size_t i = 0; i < v.size(); ++i)
				{
					if (v[i] == "hash") cur->hash_comment = true;
					else if (v[i] == "slash") cur->slash_comment = true;
					else if (v[i] == "star") cur->star_comment = true;
					else if (v[i] == "dash") cur->dash_comment = true;
					else if (v[i] == "percent") cur->percent_comment = true;
					else if (v[i] == "ruby_begin") cur->ruby_begin_comment = true;
					else
					{
						this->error = "unknown comment style '" + v[i] + "' for " + cur->code;
						return -1;
					}
				}
			}
			else if (key == "strings")
			{
				std::vector<std::string> v = profile_split_list(value);
				for (size_t i = 0; i < v.size(); ++i)
				{
					if (v[i] == "double") cur->double_string = true;
					else if (v[i] == "single") cur->single_string = true;
					else if (v[i] == "backtick") cur->backtick_string = true;
					else if (v[i] == "triple") cur->triple_string = true;
					else if (v[i] == "lua_long") cur->lua_long_string = true;
					else if (v[i] == "objc_at") cur->objc_at_string = true;
					else
					{
						this->error = "unknown string style '" + v[i] + "' for " + cur->code;
						return -1;
					}
				}
			}
			else if (key == "class")
			{
				std::vector<std::string> v = profile_split_list(value);
				cur->class_words.insert(cur->class_words.end(), v.begin(), v.end());
			}
			else if (key == "function")
			{
				std::vector<std::string> v = profile_split_list(value);
				cur->function_words.insert(cur->function_words.end(), v.begin(), v.end());
			}
			else if (key == "control")
			{
				std::vector<std::string> v = profile_split_list(value);
				cur->control_words.insert(cur->control_words.end(), v.begin(), v.end());
			}
			else if (key == "import")
			{
				std::vector<std::string> v = profile_split_list(value);
				cur->import_words.insert(cur->import_words.end(), v.begin(), v.end());
			}
			else if (key == "modifier")
			{
				std::vector<std::string> v = profile_split_list(value);
				cur->modifier_words.insert(cur->modifier_words.end(), v.begin(), v.end());
			}
			else if (key == "type")
			{
				std::vector<std::string> v = profile_split_list(value);
				cur->type_words.insert(cur->type_words.end(), v.begin(), v.end());
			}
			else if (key == "literal")
			{
				std::vector<std::string> v = profile_split_list(value);
				cur->literal_words.insert(cur->literal_words.end(), v.begin(), v.end());
			}
			else if (key == "annotation")
			{
				std::vector<std::string> v = profile_split_list(value);
				cur->annotation_prefixes.insert(v.begin(), v.end());
				cur->prefix_chars.insert(v.begin(), v.end());
			}
			else if (key == "prefix")
			{
				std::vector<std::string> v = profile_split_list(value);
				cur->prefix_chars.insert(v.begin(), v.end());
			}
			else if (key == "branch")
			{
				std::vector<std::string> v = profile_split_list(value);
				cur->branch_words.insert(v.begin(), v.end());
			}
			else if (key == "blockpair")
			{
				size_t eq = value.find('=');
				if (eq == std::string::npos || eq == 0 || eq + 1 >= value.size())
				{
					this->error = "blockpair expects open=close for " + cur->code;
					return -1;
				}
				cur->block_pairs[profile_trim(value.substr(0, eq))] = profile_trim(value.substr(eq + 1));
			}
			else
			{
				this->error = "unknown profile key '" + key + "' in " + cur->code;
				return -1;
			}
		}
		in.close();
		if (parsed.empty())
		{
			this->error = "no language profiles in " + path;
			return -1;
		}
		for (size_t i = 0; i < parsed.size(); ++i)
		{
			if (parsed[i].name.empty()) parsed[i].name = parsed[i].code;
			parsed[i].finalize();
			this->load_keyword_sidecar(path, parsed[i]);
			this->list.push_back(parsed[i]);
		}
		this->loaded_path = path;
		this->loaded = true;
		return 0;
	}

	int CtreeCodeProfiles::load_default(const std::string &hint)
	{
		std::string path = CtreeCodeProfiles::default_profile_path(hint);
		if (!path.empty() && 0 == this->load_file(path)) return 0;
		this->error = "tree language profile data not found (set IWANT_TREE_PROFILE or IWANT_TREE_HOME); using generic fallback";
		return -1;
	}

	std::string CtreeCodeProfiles::default_profile_path(const std::string &hint)
	{
		std::vector<std::string> candidates;
		const char *env;
		std::string file = "/tree_languages.kdb";

		if (!hint.empty())
		{
			candidates.push_back(hint);
			if (hint[hint.size() - 1] != '/' && hint[hint.size() - 1] != '\\') candidates.push_back(hint + file);
		}
		env = getenv("IWANT_TREE_PROFILE");
		if (env && *env) candidates.push_back(env);
		env = getenv("IWANT_TREE_HOME");
		if (env && *env) candidates.push_back(std::string(env) + "/ai/tree-class/knowledge/tree_languages.kdb");
		candidates.push_back("ai/tree-class/knowledge/tree_languages.kdb");
		candidates.push_back("../../ai/tree-class/knowledge/tree_languages.kdb");
		candidates.push_back("../ai/tree-class/knowledge/tree_languages.kdb");
		candidates.push_back("src/tree/../../ai/tree-class/knowledge/tree_languages.kdb");
		candidates.push_back(std::string(__FILE__) + "/../../../../ai/tree-class/knowledge/tree_languages.kdb");
		{
			std::string f = __FILE__;
			size_t slash = f.find_last_of("/\\");
			if (slash != std::string::npos)
			{
				std::string dir = f.substr(0, slash);
				candidates.push_back(dir + "/../../ai/tree-class/knowledge/tree_languages.kdb");
			}
		}
		for (size_t i = 0; i < candidates.size(); ++i)
		{
			std::ifstream in(candidates[i].c_str());
			if (in.is_open())
			{
				in.close();
				return candidates[i];
			}
		}
		return std::string();
	}

	int CtreeCodeProfiles::find(const std::string &language, CtreeCodeProfile &out) const
	{
		std::string l = language;
		size_t i;

		for (i = 0; i < l.size(); ++i) l[i] = (char)tolower((unsigned char)l[i]);
		if (l.empty()) return -1;
		if (l == "generic" || l == "plain" || l == "text") { out = CtreeCodeProfiles::generic_profile(); return 0; }
		for (i = 0; i < this->list.size(); ++i)
		{
			const CtreeCodeProfile &p = this->list[i];
			if (p.code == l) { out = p; return 0; }
			for (size_t k = 0; k < p.aliases.size(); ++k)
			{
				std::string a = p.aliases[k];
				for (size_t c = 0; c < a.size(); ++c) a[c] = (char)tolower((unsigned char)a[c]);
				if (a == l) { out = p; return 0; }
			}
		}
		return -1;
	}

	int CtreeCodeProfiles::find_by_extension(const std::string &extension, CtreeCodeProfile &out) const
	{
		std::string e = extension;
		size_t i;

		for (i = 0; i < e.size(); ++i) e[i] = (char)tolower((unsigned char)e[i]);
		if (e.empty()) return -1;
		for (i = 0; i < this->list.size(); ++i)
		{
			for (size_t k = 0; k < this->list[i].extensions.size(); ++k)
			{
				std::string x = this->list[i].extensions[k];
				for (size_t c = 0; c < x.size(); ++c) x[c] = (char)tolower((unsigned char)x[c]);
				if (x == e) { out = this->list[i]; return 0; }
			}
		}
		return -1;
	}

	std::vector<std::string> CtreeCodeProfiles::codes() const
	{
		std::vector<std::string> out;
		for (size_t i = 0; i < this->list.size(); ++i) out.push_back(this->list[i].code);
		return out;
	}

}

using namespace n_tree;

#ifndef TREE_CODE_PROFILE_TEST
#define TREE_CODE_PROFILE_TEST 0//1
#endif

#if TREE_CODE_PROFILE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	CtreeCodeProfiles profiles;
	printf("profiles=%d path=%s\n", (int)profiles.list.size(), profiles.loaded_path.c_str());
	return 0;
}
#endif
