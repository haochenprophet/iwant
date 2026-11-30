#include "code_vcs_status.h"
#include "code_vcs.h"
#include "code_vcs_merge.h"//code_vcs_conflict_code: git code of an unmerged path

#include <algorithm>
#include <stdio.h>

//Ccode_vcs_status (P120): status and merge-stage conflict state worker of the vcs
//engine, split out of Ccode_vcs. "status" is the legacy work tree walk (??/M against
//.code/index) and the three-way --porcelain XY view over HEAD tree/index/work tree;
//merge_index_stages/save_add_index own the stage bitmask half of the P113/P114 conflict
//state that add and merge --continue share. The load_index/walk_worktree/head_tree_files
//helpers stay in their P115 workers; this class only combines them into status output.

namespace n_code_vcs {

Ccode_vcs_status::Ccode_vcs_status()
{
	this->my_init();
}

Ccode_vcs_status::~Ccode_vcs_status()
{
}

int Ccode_vcs_status::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_status";
	this->alias = "code_vcs_status";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	this->odb = nullptr;
	this->refs = nullptr;
	this->index = nullptr;
	this->tree = nullptr;
	return 0;
}

//read the merge stages of .code/index: path -> bitmask 1<<stage (bit 1 base stage 1,
//bit 2 ours stage 2, bit 3 theirs stage 3); a missing index or one with only stage-0
//entries yields an empty map, i.e. there is no merge conflict to report
int Ccode_vcs_status::merge_index_stages(std::map<std::string, unsigned int> &stages)
{
	std::string path = code_vcs_join(this->repo_dir, "index");
	std::vector<code_vcs_index_entry> entries;
	std::string source;
	size_t i;

	stages.clear();
	if (!code_vcs_file_exists(path)) return 0;
	if (this->index->read_index(path, entries, source) != 0) return 1;
	for (i = 0; i < entries.size(); ++i)
	{
		if (entries[i].stage == 0) continue;
		stages[entries[i].path] |= 1u << entries[i].stage;
	}
	return 0;
}

//the index write side of the P114 add resolution: cmd_add already merged the added
//paths into the flat index map, this call writes them as stage 0 entries and keeps
//every other path's stage 1/2/3 entries (binary DIRC index); when no stage entry is
//left the text L1 index is written again, so merge --continue accepts the resolution
int Ccode_vcs_status::save_add_index(std::map<std::string, std::string> &index,
	const std::map<std::string, std::string> &changes)
{
	std::map<std::string, unsigned int> stages;
	std::map<std::string, std::string>::const_iterator it;

	for (it = changes.begin(); it != changes.end(); ++it) index[it->first] = it->second;
	if (this->merge_index_stages(stages) != 0) return 1;
	if (stages.empty())
	{
		if (this->tree->save_index(index) != 0) return 1;
	}
	else
	{
		//P114: resolving one path of a multi-path conflict must not drop the stages of
		//the other paths; keep every entry of another path and write stage 0 for the
		//added paths, so merge --continue still refuses until all conflicts are resolved
		std::string index_path = code_vcs_join(this->repo_dir, "index");
		std::vector<code_vcs_index_entry> entries;
		std::vector<code_vcs_index_entry> saved;
		std::string source;
		bool keep_stage = false;
		size_t k;

		if (this->index->read_index(index_path, entries, source) != 0) return 1;
		for (k = 0; k < entries.size(); ++k)
		{
			if (changes.find(entries[k].path) != changes.end()) continue;
			saved.push_back(entries[k]);
		}
		for (it = changes.begin(); it != changes.end(); ++it)
		{
			code_vcs_index_entry entry;

			entry.path = it->first;
			entry.oid = it->second;
			entry.mode = 0100644u;
			entry.stage = 0;
			saved.push_back(entry);
		}
		for (k = 0; k < saved.size(); ++k)
		{
			if (saved[k].stage != 0) keep_stage = true;
		}
		if (keep_stage)
		{
			if (this->index->save_binary_index(index_path, saved) != 0) return 1;
		}
		else if (this->tree->save_index(index) != 0) return 1;//last conflict resolved: L1 text again
	}
	return 0;
}

//three-way status (HEAD commit tree vs .code/index vs work tree); output is one
//'vcs_status_line <XY> <path>' line per changed path, '_' marks an empty column:
//X = index vs HEAD: 'A' added, 'M' modified, 'D' deleted, '_' same;
//Y = work tree vs index: 'M' modified, 'D' deleted, '_' same;
//"??" untracked; deleted files keep the other column empty ("D_", "_D");
//an unmerged path (index stage 1/2/3) prints the git conflict code UU (both
//modified), AA (both added), DU (deleted by us) or UD (deleted by them) instead of
//the two columns and is counted only in the summary's conflicts=<n> field, which is
//appended only when n > 0 so a conflict-free summary stays byte-identical
int Ccode_vcs_status::status_porcelain()
{
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> head;
	std::map<std::string, std::string> worktree;
	std::map<std::string, unsigned int> stages;
	std::map<std::string, std::string> conflict_codes;
	std::map<std::string, std::string>::const_iterator it;
	std::map<std::string, std::string>::const_iterator cit;
	std::map<std::string, unsigned int>::const_iterator sit;
	std::vector<std::string> paths;
	unsigned int staged = 0;
	unsigned int unstaged = 0;
	unsigned int untracked = 0;
	unsigned int conflicts = 0;
	size_t i;

	if (this->tree->load_index(index) != 0) return 1;
	if (this->merge_index_stages(stages) != 0) return 1;
	if (this->refs->head_tree_files(head) != 0) return 1;
	if (this->tree->walk_worktree(this->repo_root, "", 0, worktree) != 0) return 1;
	for (sit = stages.begin(); sit != stages.end(); ++sit)
	{
		conflict_codes[sit->first] = code_vcs_conflict_code(sit->second);
	}
	for (it = index.begin(); it != index.end(); ++it) paths.push_back(it->first);
	for (it = head.begin(); it != head.end(); ++it) paths.push_back(it->first);
	for (it = worktree.begin(); it != worktree.end(); ++it) paths.push_back(it->first);
	for (cit = conflict_codes.begin(); cit != conflict_codes.end(); ++cit)
	{
		paths.push_back(cit->first);//an unmerged path may be in none of the three sides
	}
	std::sort(paths.begin(), paths.end());
	paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
	for (i = 0; i < paths.size(); ++i)
	{
		const std::string &path = paths[i];
		std::map<std::string, std::string>::const_iterator ci = conflict_codes.find(path);
		std::map<std::string, std::string>::const_iterator hi;
		std::map<std::string, std::string>::const_iterator ii;
		std::map<std::string, std::string>::const_iterator wi;
		bool in_head;
		bool in_index;
		bool in_work;
		char x = '_';
		char y = '_';

		if (ci != conflict_codes.end())
		{
			printf("vcs_status_line %s %s\n", ci->second.c_str(), path.c_str());
			++conflicts;
			continue;
		}
		hi = head.find(path);
		ii = index.find(path);
		wi = worktree.find(path);
		in_head = hi != head.end();
		in_index = ii != index.end();
		in_work = wi != worktree.end();
		if (!in_head && !in_index)
		{
			printf("vcs_status_line ?? %s\n", path.c_str());
			++untracked;
			continue;
		}
		if (!in_head && in_index) x = 'A';
		else if (in_head && !in_index) x = 'D';
		else if (code_vcs_lower(hi->second) != code_vcs_lower(ii->second)) x = 'M';
		if (in_index)
		{
			if (!in_work) y = 'D';
			else if (!wi->second.empty() && code_vcs_lower(wi->second) != code_vcs_lower(ii->second)) y = 'M';
		}
		if (x == 'A' || x == 'M' || x == 'D') ++staged;
		if (y == 'M' || y == 'D') ++unstaged;
		if (x == '_' && y == '_') continue;//tracked and unchanged: nothing to report
		printf("vcs_status_line %c%c %s\n", x, y, path.c_str());
	}
	if (conflicts > 0)
	{
		printf("vcs_status=ok staged=%u unstaged=%u untracked=%u conflicts=%u\n",
			staged, unstaged, untracked, conflicts);
	}
	else
	{
		printf("vcs_status=ok staged=%u unstaged=%u untracked=%u\n", staged, unstaged, untracked);
	}
	return 0;
}

//legacy status walk (P109): every work tree file below <dir> that is tracked in the
//index is hashed and compared with its index blob oid; an index miss counts as "??"
//untracked and a different oid as "M" modified. This walk is only used by
//status [--short]; the three-way mode uses Ccode_vcs_tree::walk_worktree instead.
int Ccode_vcs_status::walk_status(const std::string &dir, const std::string &rel, int depth,
	std::map<std::string, std::string> &index, std::map<std::string, std::string> &hits,
	int &untracked, int &modified)
{
	std::vector<std::string> names;
	std::vector<int> is_dir;
	size_t i;

	if (depth > CODE_VCS_MAX_DEPTH)
	{
		code_vcs_warn("work tree too deep, skipped: " + dir);
		return 0;
	}
	if (code_vcs_list_dir(dir, names, is_dir) != 0)
	{
		if (depth == 0)
		{
			code_vcs_error("can not open work tree: " + dir);
			return 1;
		}
		code_vcs_warn("can not open directory: " + dir);
		return 0;
	}
	for (i = 0; i < names.size(); ++i)
	{
		std::string child_rel = rel.empty() ? names[i] : rel + "/" + names[i];
		std::string full = code_vcs_join(dir, names[i]);

		if (depth == 0 && names[i] == ".code") continue;//never report the repository itself
		if (full.size() > CODE_VCS_MAX_PATH)
		{
			code_vcs_warn("path too long, skipped: " + full);
			continue;
		}
		if (is_dir[i])
		{
			if (this->walk_status(full, child_rel, depth + 1, index, hits, untracked, modified) != 0) return 1;
			continue;
		}
		{
			std::map<std::string, std::string>::const_iterator it = index.find(child_rel);
			if (it == index.end())
			{
				hits[child_rel] = "??";
				++untracked;
				continue;
			}
			{
				std::string sha;
				int ret = this->odb->hash_file_blob(full, sha);
				if (ret == 1)
				{
					code_vcs_warn("file too large, skipped: " + child_rel);
					continue;
				}
				if (ret != 0)
				{
					code_vcs_warn("can not read file: " + child_rel);
					continue;
				}
				if (code_vcs_lower(it->second) != sha)
				{
					hits[child_rel] = "M";
					++modified;
				}
			}
		}
	}
	return 0;
}

//vcs status [--short|--porcelain]: the option parsing and the repository lookup stay
//on the command layer path (Ccode_vcs &vcs), then delegate to the walk above
int Ccode_vcs_status::cmd_status(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	int short_mode = 0;
	int porcelain = 0;
	size_t i;
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> hits;
	std::map<std::string, std::string>::const_iterator it;
	int untracked = 0;
	int modified = 0;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--short" || args[i] == "-s") short_mode = 1;
		else if (args[i] == "--porcelain") porcelain = 1;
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
	if (porcelain) return this->status_porcelain();//new three-way XY mode
	if (this->tree->load_index(index) != 0) return 1;
	if (this->walk_status(this->repo_root, "", 0, index, hits, untracked, modified) != 0) return 1;
	if (!short_mode) printf("vcs_status=ok untracked=%d modified=%d\n", untracked, modified);
	for (it = hits.begin(); it != hits.end(); ++it)
	{
		printf("vcs_status_line %s %s\n", it->second.c_str(), it->first.c_str());
	}
	return 0;
}

}

#ifndef CODE_VCS_STATUS_TEST
#define CODE_VCS_STATUS_TEST 0//1
#endif

#if CODE_VCS_STATUS_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
