#include "code_vcs_diff.h"
#include "code_vcs.h"

#include <algorithm>
#include <stdio.h>

//Ccode_vcs_diff (P120): line diff writer of the vcs engine, split out of Ccode_vcs.
//"diff" is work tree vs .code/index, "diff --cached" is index vs HEAD tree; every
//changed text file gets one simplified unified block (after trimming the common
//prefix/suffix lines) with the 200 changed line output cap and the binary/16 MiB
//skip rule, then the vcs_diff=ok statistics line is printed.

namespace n_code_vcs {

#define CODE_VCS_DIFF_MAX ((size_t)(16*1024*1024))//diff skips a file whose side is larger
#define CODE_VCS_DIFF_MAX_LINES 200//changed output lines per file (cap, not counted as result)
#define CODE_VCS_DIFF_SIDE_LINES (CODE_VCS_DIFF_MAX_LINES / 2)//'-' / '+' output lines per file

//emit one simplified unified diff: '--- a/<path>', '+++ b/<path>', one '@@' hunk header,
//then '-' lines (old side) and '+' lines (new side); common prefix/suffix lines are trimmed,
//changed output is capped per file. Returns 0 emitted, 1 skipped (binary or oversized).
static int code_vcs_emit_diff(const std::string &path,
	const std::vector<unsigned char> &old_data, const std::vector<unsigned char> &new_data,
	unsigned long long &added, unsigned long long &removed, unsigned long long &skipped)
{
	std::vector<std::string> old_lines;
	std::vector<std::string> new_lines;
	size_t prefix = 0;
	size_t suffix = 0;
	size_t old_mid;
	size_t new_mid;
	size_t i;
	long long old_start;
	long long new_start;
	unsigned int emitted_neg = 0;
	unsigned int emitted_pos = 0;

	if (old_data.size() > CODE_VCS_DIFF_MAX || new_data.size() > CODE_VCS_DIFF_MAX ||
		code_vcs_payload_binary(old_data) || code_vcs_payload_binary(new_data))
	{
		++skipped;
		return 1;
	}
	code_vcs_split_lines(old_data, old_lines);
	code_vcs_split_lines(new_data, new_lines);
	while (prefix < old_lines.size() && prefix < new_lines.size() &&
		old_lines[prefix] == new_lines[prefix])
	{
		++prefix;
	}
	while (suffix < old_lines.size() - prefix && suffix < new_lines.size() - prefix &&
		old_lines[old_lines.size() - 1 - suffix] == new_lines[new_lines.size() - 1 - suffix])
	{
		++suffix;
	}
	old_mid = old_lines.size() - prefix - suffix;
	new_mid = new_lines.size() - prefix - suffix;
	if (old_mid == 0 && new_mid == 0) return 0;
	added += new_mid;
	removed += old_mid;
	old_start = (long long)prefix + (old_mid > 0 ? 1 : 0);
	new_start = (long long)prefix + (new_mid > 0 ? 1 : 0);
	printf("--- a/%s\n", path.c_str());
	printf("+++ b/%s\n", path.c_str());
	printf("@@ -%lld,%llu +%lld,%llu @@\n", old_start, (unsigned long long)old_mid,
		new_start, (unsigned long long)new_mid);
	for (i = 0; i < old_mid && emitted_neg < CODE_VCS_DIFF_SIDE_LINES; ++i, ++emitted_neg)
	{
		printf("-%s\n", old_lines[prefix + i].c_str());
	}
	for (i = 0; i < new_mid && emitted_pos < CODE_VCS_DIFF_SIDE_LINES; ++i, ++emitted_pos)
	{
		printf("+%s\n", new_lines[prefix + i].c_str());
	}
	return 0;
}

Ccode_vcs_diff::Ccode_vcs_diff()
{
	this->my_init();
}

Ccode_vcs_diff::~Ccode_vcs_diff()
{
}

int Ccode_vcs_diff::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_diff";
	this->alias = "code_vcs_diff";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	this->odb = nullptr;
	this->refs = nullptr;
	this->tree = nullptr;
	return 0;
}

//line diff: default compares work tree vs index, --cached compares index vs HEAD;
//output per changed text file: '--- a/<path>', '+++ b/<path>', '@@ ... @@', '-'/'+' lines;
//binary or oversized sides are skipped and counted; no changes => files=0 exit 0
int Ccode_vcs_diff::cmd_diff(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	int cached = 0;
	size_t i;
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> head;
	std::map<std::string, std::string> worktree;
	const std::map<std::string, std::string> *old_map = nullptr;
	const std::map<std::string, std::string> *new_map = nullptr;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> paths;
	std::string head_ref;
	std::string head_sha;
	unsigned long long added = 0;
	unsigned long long removed = 0;
	unsigned long long skipped = 0;
	unsigned int files = 0;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--cached") cached = 1;
		else
		{
			code_vcs_error("unknown option: " + args[i]);
			return 1;
		}
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->tree->load_index(index) != 0) return 1;
	if (this->refs->read_head(head_ref, head_sha) < 0) return 1;
	if (!cached && head_sha.empty())
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	if (cached)
	{
		if (this->refs->head_tree_files(head) != 0) return 1;
		old_map = &head;
		new_map = &index;
		for (it = index.begin(); it != index.end(); ++it) paths.push_back(it->first);
		for (it = head.begin(); it != head.end(); ++it) paths.push_back(it->first);
	}
	else
	{
		if (this->tree->walk_worktree(this->repo_root, "", 0, worktree) != 0) return 1;
		old_map = &index;
		new_map = &worktree;
		for (it = index.begin(); it != index.end(); ++it) paths.push_back(it->first);
	}
	std::sort(paths.begin(), paths.end());
	paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
	for (i = 0; i < paths.size(); ++i)
	{
		const std::string &path = paths[i];
		std::map<std::string, std::string>::const_iterator oi = old_map->find(path);
		std::map<std::string, std::string>::const_iterator ni = new_map->find(path);
		bool in_old = oi != old_map->end();
		bool in_new = ni != new_map->end();
		std::vector<unsigned char> old_payload;
		std::vector<unsigned char> new_payload;

		if (in_old && in_new &&
			code_vcs_lower(oi->second) == code_vcs_lower(ni->second)) continue;
		if (!cached && in_new && ni->second.empty())
		{
			code_vcs_warn("file content unknown, skipped: " + path);
			++skipped;
			continue;
		}
		if (in_old)
		{
			if (this->odb->read_blob_payload(code_vcs_lower(oi->second), old_payload) != 0) return 1;
		}
		if (in_new)
		{
			if (cached)
			{
				if (this->odb->read_blob_payload(code_vcs_lower(ni->second), new_payload) != 0) return 1;
			}
			else
			{
				int ret = this->odb->read_file(code_vcs_native_path(this->repo_root, path),
					new_payload, CODE_VCS_DIFF_MAX);

				if (ret == 1)
				{
					++skipped;
					continue;
				}
				if (ret != 0)
				{
					code_vcs_error("can not read file: " + path);
					return 1;
				}
			}
		}
		if (code_vcs_emit_diff(path, old_payload, new_payload, added, removed, skipped) == 0)
		{
			++files;
		}
	}
	printf("vcs_diff=ok files=%u added=%llu removed=%llu skipped=%llu\n", files, added, removed, skipped);
	return 0;
}

}

#ifndef CODE_VCS_DIFF_TEST
#define CODE_VCS_DIFF_TEST 0//1
#endif

#if CODE_VCS_DIFF_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
