#include "code_vcs_submodule.h"
#include "code_vcs.h"
#include "code_vcs_tree.h"//code_vcs_path_split: submodule path guard

#include <algorithm>
#include <ctype.h>
#include <set>
#include <stdio.h>

//Ccode_vcs_submodule (P147): read-only .gitmodules worker of the vcs engine. The command
//reads the work tree file <repo_root>/.gitmodules with the git config ini grammar and
//prints one "vcs_submodule_line <name> <path> <url>" per [submodule "<name>"] section,
//sorted by path, then "vcs_submodule=ok count=N"; a missing file is count=0 and a
//malformed one is "vcs_error: invalid .gitmodules: <detail>" + exit 1. The file-local
//helpers below are the only parser, the worker writes nothing and needs no repository
//state beyond the work tree root. code_vcs_is_gitlink_oid is shared with the status and
//tree workers (it is the P146 placeholder test of a mode 160000 tree/index entry).

namespace n_code_vcs {
namespace {

	//one parsed [submodule "<name>"] section
	struct code_vcs_submodule_entry
	{
		std::string name;//section name, the "name" of .gitmodules
		std::string path;//work tree relative submodule path, '/'-separated
		std::string url;//fetch url
	};

	std::string code_vcs_submodule_trim(const std::string &text)
	{
		size_t first = 0;
		size_t last = text.size();

		while (first < last && isspace((unsigned char)text[first])) ++first;
		while (last > first && isspace((unsigned char)text[last - 1])) --last;
		return text.substr(first, last - first);
	}

	//strip a git config comment: '#' or ';' outside double quotes starts a comment that runs
	//to the end of the line, so a quoted section name/url is protected and "[x] # tail" works
	std::string code_vcs_submodule_strip_comment(const std::string &line)
	{
		bool quoted = false;
		size_t i;

		for (i = 0; i < line.size(); ++i)
		{
			char c = line[i];

			if (c == '"' && (i == 0 || line[i - 1] != '\\')) quoted = !quoted;
			else if (!quoted && (c == '#' || c == ';')) return line.substr(0, i);
		}
		return line;
	}

	//decode one config value: a fully quoted value loses its quotes and understands the
	//\" \\ \n \t escapes; an unquoted value is kept verbatim. A stray quote is bad format.
	//out must not alias value (it is cleared before decoding).
	bool code_vcs_submodule_unquote(const std::string &value, std::string &out)
	{
		std::string raw;
		size_t i = 0;

		out.clear();
		if (value.size() >= 2 && value[0] == '"' && value[value.size() - 1] == '"')
		{
			raw = value.substr(1, value.size() - 2);
			while (i < raw.size())
			{
				char c = raw[i];

				if (c == '\\' && i + 1 < raw.size())
				{
					char next = raw[i + 1];

					if (next == '"' || next == '\\') out.push_back(next);
					else if (next == 'n') out.push_back('\n');
					else if (next == 't') out.push_back('\t');
					else
					{
						out.push_back(c);
						out.push_back(next);
					}
					i += 2;
					continue;
				}
				out.push_back(c);
				++i;
			}
			return true;
		}
		if (value.find('"') != std::string::npos) return false;
		out = value;
		return true;
	}

	//parse one "[submodule \"<name>\"]" header: 0 ok / 1 bad format with a detail in err
	int code_vcs_submodule_section(const std::string &line, std::string &name,
		std::string &err)
	{
		size_t close = line.rfind(']');
		std::string inner;
		std::string keyword;
		size_t pos = 0;

		name.clear();
		err.clear();
		if (line.empty() || line[0] != '[')
		{
			err = "missing '[' in section header";
			return 1;
		}
		if (close == std::string::npos || close == 0)
		{
			err = "unterminated section header";
			return 1;
		}
		if (!code_vcs_submodule_trim(line.substr(close + 1)).empty())
		{
			err = "text after the section header";
			return 1;
		}
		inner = code_vcs_submodule_trim(line.substr(1, close - 1));
		while (pos < inner.size() && !isspace((unsigned char)inner[pos])) ++pos;
		keyword = code_vcs_lower(inner.substr(0, pos));
		if (keyword != "submodule")
		{
			err = "not a submodule section: " + line;
			return 1;
		}
		inner = code_vcs_submodule_trim(inner.substr(pos));
		if (inner.size() < 2 || inner[0] != '"' || inner[inner.size() - 1] != '"')
		{
			err = "missing quoted submodule name";
			return 1;
		}
		name = inner.substr(1, inner.size() - 2);
		if (name.empty())
		{
			err = "empty submodule name";
			return 1;
		}
		if (name.find('"') != std::string::npos)
		{
			err = "invalid submodule name";
			return 1;
		}
		return 0;
	}

	bool code_vcs_submodule_entry_less(const code_vcs_submodule_entry &a,
		const code_vcs_submodule_entry &b)
	{
		if (a.path != b.path) return a.path < b.path;
		return a.name < b.name;
	}

	//parse a whole .gitmodules text: 0 ok / 1 bad format with a detail in err. The caller
	//prefixes the line number of the first failing line (section or key=value line).
	int code_vcs_submodule_parse(const std::string &text,
		std::vector<code_vcs_submodule_entry> &entries, std::string &err)
	{
		std::set<std::string> names;
		std::set<std::string> paths;
		size_t pos = 0;
		unsigned int line_no = 0;
		bool in_section = false;
		size_t i;

		entries.clear();
		err.clear();
		if (text.size() >= 3 && (unsigned char)text[0] == 0xef &&
			(unsigned char)text[1] == 0xbb && (unsigned char)text[2] == 0xbf) pos = 3;
		while (pos <= text.size())
		{
			size_t end = text.find('\n', pos);
			std::string raw;
			std::string line;
			char num[32];

			++line_no;
			if (end == std::string::npos)
			{
				raw = text.substr(pos);
				pos = text.size() + 1;
			}
			else
			{
				raw = text.substr(pos, end - pos);
				pos = end + 1;
			}
			if (!raw.empty() && raw[raw.size() - 1] == '\r') raw.erase(raw.size() - 1);
			line = code_vcs_submodule_trim(code_vcs_submodule_strip_comment(raw));
			if (line.empty()) continue;
			snprintf(num, sizeof(num), "%u", line_no);
			if (line[0] == '[')
			{
				code_vcs_submodule_entry entry;
				std::string detail;

				if (code_vcs_submodule_section(line, entry.name, detail) != 0)
				{
					err = "line " + std::string(num) + ": " + detail;
					return 1;
				}
				entries.push_back(entry);
				in_section = true;
				continue;
			}
			if (!in_section)
			{
				err = "line " + std::string(num) + ": key outside a submodule section: " + line;
				return 1;
			}
			{
				size_t eq = line.find('=');
				std::string key;
				std::string value;
				std::string decoded;

				if (eq == std::string::npos)
				{
					err = "line " + std::string(num) + ": missing '=': " + line;
					return 1;
				}
				key = code_vcs_lower(code_vcs_submodule_trim(line.substr(0, eq)));
				value = code_vcs_submodule_trim(line.substr(eq + 1));
				if (key.empty())
				{
					err = "line " + std::string(num) + ": empty key";
					return 1;
				}
				if (value.empty())
				{
					err = "line " + std::string(num) + ": empty value for " + key;
					return 1;
				}
				//decode into a different string: the unquote helper clears its output first
				if (!code_vcs_submodule_unquote(value, decoded))
				{
					err = "line " + std::string(num) + ": invalid value for " + key;
					return 1;
				}
				if (key != "path" && key != "url") continue;//branch/update/shallow/... are optional
				if (key == "path")
				{
					std::vector<std::string> parts;

					if (!entries.back().path.empty())
					{
						err = "line " + std::string(num) + ": duplicate path";
						return 1;
					}
					if (!code_vcs_path_split(decoded, parts))
					{
						err = "line " + std::string(num) + ": invalid submodule path: " + decoded;
						return 1;
					}
					entries.back().path = decoded;
				}
				else
				{
					size_t k;
					bool control = false;

					if (!entries.back().url.empty())
					{
						err = "line " + std::string(num) + ": duplicate url";
						return 1;
					}
					for (k = 0; k < decoded.size(); ++k)
					{
						unsigned char c = (unsigned char)decoded[k];

						if (c < 0x20 || c == 0x7f) control = true;
					}
					if (control || decoded.size() > CODE_VCS_MAX_PATH)
					{
						err = "line " + std::string(num) + ": invalid submodule url";
						return 1;
					}
					entries.back().url = decoded;
				}
			}
		}
		for (i = 0; i < entries.size(); ++i)
		{
			if (entries[i].path.empty())
			{
				err = "submodule " + entries[i].name + " has no path";
				return 1;
			}
			if (entries[i].url.empty())
			{
				err = "submodule " + entries[i].name + " has no url";
				return 1;
			}
			if (!names.insert(entries[i].name).second)
			{
				err = "duplicate submodule name: " + entries[i].name;
				return 1;
			}
			if (!paths.insert(entries[i].path).second)
			{
				err = "duplicate submodule path: " + entries[i].path;
				return 1;
			}
		}
		std::sort(entries.begin(), entries.end(), code_vcs_submodule_entry_less);
		return 0;
	}

}

//P146 placeholder test: a 64 hex .code object name whose last 24 hex chars are '0' is the
//zero padded 20 byte SHA-1 of a mode 160000 gitlink (never a SHA-256 content address)
bool code_vcs_is_gitlink_oid(const std::string &oid)
{
	size_t i;

	if (!code_vcs_is_sha(oid)) return false;
	for (i = 40; i < oid.size(); ++i)
	{
		if (oid[i] != '0') return false;
	}
	return true;
}

Ccode_vcs_submodule::Ccode_vcs_submodule()
{
	this->my_init();
}

Ccode_vcs_submodule::~Ccode_vcs_submodule()
{
}

int Ccode_vcs_submodule::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_submodule";
	this->alias = "code_vcs_submodule";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	this->odb = nullptr;
	return 0;
}

//vcs submodule: list the [submodule "<name>"] sections of the work tree .gitmodules as
//"vcs_submodule_line <name> <path> <url>" lines sorted by path (the git submodule status
//order) followed by "vcs_submodule=ok count=N"; a missing file is count=0 and a malformed
//file is "vcs_error: invalid .gitmodules: <detail>" exit 1. Read-only: find_index_repo
//accepts a .git or .code work tree, no file is written.
int Ccode_vcs_submodule::cmd_submodule(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::vector<code_vcs_submodule_entry> entries;
	std::string path;
	std::string text;
	std::string err;
	size_t i;

	if (args.size() > 1)
	{
		code_vcs_error("usage: submodule");
		return 1;
	}
	this->cwd = vcs.cwd;
	this->repo_root.clear();
	this->repo_dir.clear();
	if (!vcs.find_index_repo())
	{
		code_vcs_error("not a repository (no .git or .code directory from " + this->cwd + ")");
		return 1;
	}
	this->repo_root = vcs.repo_root;
	this->repo_dir = vcs.repo_dir;
	path = code_vcs_join(this->repo_root, ".gitmodules");
	if (!code_vcs_file_exists(path))
	{
		printf("vcs_submodule=ok count=0\n");
		return 0;
	}
	if (this->odb->read_text(path, text, CODE_VCS_SUBMODULE_MAX_FILE) != 0)
	{
		code_vcs_error("can not read .gitmodules: " + path);
		return 1;
	}
	if (code_vcs_submodule_parse(text, entries, err) != 0)
	{
		code_vcs_error("invalid .gitmodules: " + err);
		return 1;
	}
	for (i = 0; i < entries.size(); ++i)
	{
		printf("vcs_submodule_line %s %s %s\n", entries[i].name.c_str(),
			entries[i].path.c_str(), entries[i].url.c_str());
	}
	printf("vcs_submodule=ok count=%llu\n", (unsigned long long)entries.size());
	return 0;
}

}

#ifndef CODE_VCS_SUBMODULE_TEST
#define CODE_VCS_SUBMODULE_TEST 0//1
#endif

#if CODE_VCS_SUBMODULE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
