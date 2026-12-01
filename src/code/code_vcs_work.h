#ifndef CODE_VCS_WORK_H
#define CODE_VCS_WORK_H

#include "object/object.h"
#include <string>
#include <vector>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the add/commit/checkout entry points

	//Ccode_vcs_work: add/commit/checkout command layer of the vcs engine (P141 split out of
	//Ccode_vcs, which keeps three one line delegates):
	//  - add <path>...: the argument count and path existence guard (an empty or missing
	//    argument is "path not found" before the first index write), the repository
	//    rooted/relative staging through Ccode_vcs_repo::add_path + Ccode_vcs_tree
	//    (load_index, walk_add/add_file, an already staged path is replaced), the
	//    P113/P114 conflict stage rewrite through Ccode_vcs_status::save_add_index (the
	//    stage 1/2/3 entries of an added path become one stage 0 entry, the other unmerged
	//    paths stay) and the frozen "vcs_add_line <oid> <path>" / "vcs_add=ok added=N"
	//    output lines;
	//  - commit -m <msg> [-a]: the P117 stop guards (refused while .code/CHERRY_PICK_HEAD
	//    or .code/REBASE_HEAD exists, checked after the repository discovery and before
	//    the Ccode_vcs_commit argument parse; the MERGE_HEAD guard and the whole commit
	//    body stay in the P115 Ccode_vcs_commit worker) and the one line forward;
	//  - checkout <branch|commit>: the same P117 stop guards and the one line forward to
	//    Ccode_vcs_tree::cmd_checkout (the dirty work tree refusal and the MERGE_HEAD
	//    guard stay in the P115 tree worker).
	//The worker owns no state of its own: it reads cwd/repo_dir/tree/status/repo/commit
	//from the Ccode_vcs argument exactly like the pre-split command bodies did, so no
	//sync_repo publication is needed and the command layer only forwards.
	//missing behavior: add has no --all/--update/--force/--dry-run, no pathspec magic or
	//exclusion and no --chmod (the tree/index staging layer only stages existing files);
	//commit/checkout own no option parsing (the commit -m/-a/--author/--date parse and the
	//checkout tree materialization are in the P115 workers), and the stop guards treat any
	//CHERRY_PICK_HEAD/REBASE_HEAD file as a state marker without validating its contents.
	class Ccode_vcs_work : public Object
	{
	public:
		Ccode_vcs_work();
		~Ccode_vcs_work();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_work); }
	public://sub commands (wrapped by Ccode_vcs::cmd_add/cmd_commit/cmd_checkout)
		int cmd_add(std::vector<std::string> &args, Ccode_vcs &vcs);//add <path>...
		int cmd_commit(std::vector<std::string> &args, Ccode_vcs &vcs);//commit -m <msg> [-a] (P117 stop guards + forward)
		int cmd_checkout(std::vector<std::string> &args, Ccode_vcs &vcs);//checkout <branch|commit> (P117 stop guards + forward)
	};
}

using namespace n_code_vcs;

#endif
