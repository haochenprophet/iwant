#include "code_vcs_rev.h"
#include "code_vcs.h"

#include <stdio.h>

//Ccode_vcs_rev (P137): revision resolution and history command layer of the vcs engine,
//split out of Ccode_vcs. rev-parse owns the argument/trim handling and reports the oid
//that Ccode_vcs_refs::resolve_rev resolved; log and rev-list stay thin forwards to
//Ccode_vcs_commit (P115), which keeps the only copy of the first-parent walk.

namespace n_code_vcs {

Ccode_vcs_rev::Ccode_vcs_rev()
{
	this->my_init();
}

Ccode_vcs_rev::~Ccode_vcs_rev()
{
}

int Ccode_vcs_rev::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_rev";
	this->alias = "code_vcs_rev";
	return 0;
}

//vcs rev-parse <rev>: print one "vcs_rev=<oid>" line for a HEAD/detached HEAD, a full
//object name, an explicit refs/... name or a short refs/heads/<name>. The ref layer owns
//the grammar and the packed-refs merge; a missing repository or an unknown revision is
//the same "vcs_error: ..." + exit 1 the pre-split command body printed.
int Ccode_vcs_rev::cmd_rev_parse(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string rev;
	std::string sha;

	if (args.size() != 2 || args[1].empty())
	{
		code_vcs_error("usage: rev-parse <rev>");
		return 1;
	}
	rev = args[1];
	code_vcs_trim(rev);
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
		return 1;
	}
	if (vcs.refs.resolve_rev(rev, sha) != 0)
	{
		code_vcs_error("unknown revision: " + rev);
		return 1;
	}
	printf("vcs_rev=%s\n", sha.c_str());
	return 0;
}

//vcs log: the first-parent history walk lives in Ccode_vcs_commit (P115); the command
//object reaches it through this worker, so no traversal code is duplicated
int Ccode_vcs_rev::cmd_log(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	return vcs.commit.cmd_log(args, vcs);
}

//vcs rev-list [--max-count N]: same delegation as log; the walk and the option parse
//stay in Ccode_vcs_commit (P115)
int Ccode_vcs_rev::cmd_rev_list(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	return vcs.commit.cmd_rev_list(args, vcs);
}

}

#ifndef CODE_VCS_REV_TEST
#define CODE_VCS_REV_TEST 0//1
#endif

#if CODE_VCS_REV_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
