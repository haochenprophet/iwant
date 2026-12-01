#include "code_vcs_work.h"
#include "code_vcs.h"

#include <stdio.h>

//Ccode_vcs_work (P141): add/commit/checkout command layer of the vcs engine, split out of
//Ccode_vcs. The add command body and the P117 cherry-pick/rebase stop guards of the
//commit/checkout wrappers moved verbatim (member accesses rewritten to the Ccode_vcs
//argument, this->find_repo() to vcs.find_repo()), so every output line, stderr line and
//exit code stays byte identical; the command layer keeps three one line delegates. The
//staging stays Ccode_vcs_repo::add_path + Ccode_vcs_tree.load_index, the conflict stage
//rewrite stays Ccode_vcs_status::save_add_index, the commit body stays Ccode_vcs_commit
//(with its MERGE_HEAD guard) and the checkout body stays Ccode_vcs_tree (with its dirty
//work tree and MERGE_HEAD guards), so no staging/commit/checkout algorithm is duplicated
//here.

namespace n_code_vcs {

Ccode_vcs_work::Ccode_vcs_work()
{
	this->my_init();
}

Ccode_vcs_work::~Ccode_vcs_work()
{
}

int Ccode_vcs_work::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_work";
	this->alias = "code_vcs_work";
	return 0;
}

//P141: "add <path>..." hashes the blobs and stages them in .code/index. Every argument
//must exist (an empty or missing argument is "path not found", checked before the first
//index write); the staging itself is Ccode_vcs_repo::add_path (repository rooted/relative
//path guard + Ccode_vcs_tree::walk_add/add_file), and Ccode_vcs_status::save_add_index
//rewrites the P113/P114 conflict stages (the stage 1/2/3 entries of an added path become
//one stage 0 entry). The frozen output is one "vcs_add_line <oid> <path>" per changed path
//and "vcs_add=ok added=N".
int Ccode_vcs_work::cmd_add(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> changes;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> targets;
	size_t i;

	if (args.size() < 2)
	{
		code_vcs_error("usage: add <path>...");
		return 1;
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
		return 1;
	}
	for (i = 1; i < args.size(); ++i)
	{
		std::string full;

		if (args[i].empty())
		{
			code_vcs_error("path not found: " + args[i]);
			return 1;
		}
		full = code_vcs_is_abs(args[i]) ? code_vcs_normalize(args[i]) :
			code_vcs_normalize(code_vcs_join(vcs.cwd, args[i]));
		if (!code_vcs_file_exists(full) && !code_vcs_dir_exists(full))
		{
			code_vcs_error("path not found: " + args[i]);
			return 1;
		}
		targets.push_back(args[i]);
	}
	if (vcs.tree.load_index(index) != 0) return 1;
	for (i = 0; i < targets.size(); ++i)
	{
		if (vcs.repo.add_path(targets[i], changes, vcs) != 0) return 1;
	}
	if (!changes.empty())
	{
		if (vcs.status.save_add_index(index, changes) != 0) return 1;
	}
	for (it = changes.begin(); it != changes.end(); ++it)
	{
		printf("vcs_add_line %s %s\n", it->second.c_str(), it->first.c_str());
	}
	printf("vcs_add=ok added=%u\n", (unsigned int)changes.size());
	return 0;
}

//P117: commit and checkout are refused while a cherry-pick or rebase is stopped; the
//guards run after the repository discovery and before the Ccode_vcs_commit argument parse
//exactly like the pre-split command layer. The merge in progress guard and the whole commit
//body stay in the Ccode_vcs_commit worker.
int Ccode_vcs_work::cmd_commit(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	if (vcs.find_repo())
	{
		if (code_vcs_cherry_pick_in_progress(vcs.repo_dir))
		{
			code_vcs_error("cherry-pick in progress (use cherry-pick --continue or --abort)");
			return 1;
		}
		if (code_vcs_rebase_in_progress(vcs.repo_dir))
		{
			code_vcs_error("rebase in progress (use rebase --continue or --abort)");
			return 1;
		}
	}
	return vcs.commit.cmd_commit(args, vcs);
}

//P115: checkout materialization (and its dirty work tree / MERGE_HEAD guards) stays in the
//Ccode_vcs_tree worker; P117: the switch is refused while a cherry-pick or rebase is stopped,
//with the same guards as commit above.
int Ccode_vcs_work::cmd_checkout(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	if (vcs.find_repo())
	{
		if (code_vcs_cherry_pick_in_progress(vcs.repo_dir))
		{
			code_vcs_error("cherry-pick in progress (use cherry-pick --continue or --abort)");
			return 1;
		}
		if (code_vcs_rebase_in_progress(vcs.repo_dir))
		{
			code_vcs_error("rebase in progress (use rebase --continue or --abort)");
			return 1;
		}
	}
	return vcs.tree.cmd_checkout(args, vcs);
}

}

#ifndef CODE_VCS_WORK_TEST
#define CODE_VCS_WORK_TEST 0//1
#endif

#if CODE_VCS_WORK_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
