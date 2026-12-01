#ifndef CODE_VCS_BRANCH_H
#define CODE_VCS_BRANCH_H

#include "object/object.h"
#include <string>
#include <vector>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the branch/tag/pack-refs entry points

	//Ccode_vcs_branch: branch/tag/packed-refs command layer of the vcs engine (P139 split
	//out of Ccode_vcs, which keeps three one line delegates):
	//  - branch [<name> [<rev>]]: no name lists refs/heads ("vcs_branch_line <name> <oid>"
	//    with a " *" suffix on the checked out branch, then "vcs_branch=ok branches=N"); a
	//    name creates refs/heads/<name> at <rev> (default HEAD) through the
	//    Ccode_vcs_refs lock file + rename; "branch -d|-D <name>" deletes one branch
	//    instead: the checked out branch is always refused, -d also refuses a tip that is
	//    not an ancestor of HEAD (git "not fully merged", with a -D hint on stderr) and -D
	//    skips only that merge test; the ref store change is Ccode_vcs_refs::delete_ref
	//    (loose ref + packed-refs entry + empty directories + the branch reflog);
	//  - tag [<name> [<rev>]] [-m <message>]: no name lists refs/tags and peels every tag
	//    to its commit ("vcs_tag_line <name> <peeled>", then "vcs_tag=ok tags=N"); a name
	//    creates a lightweight ref pointing at the commit, or with -m a git-format "tag"
	//    object (object/type/tag/tagger headers, blank line, message + '\n') written
	//    through Ccode_vcs_odb and referenced by refs/tags/<name>; "tag -d <name>" deletes
	//    one tag through Ccode_vcs_refs::delete_ref (the tag object stays in the store);
	//  - pack-refs [--prune]: parses the option and calls Ccode_vcs_refs::pack_refs, the
	//    git style .code/packed-refs writer/merge (temporary file + atomic rename, a loose
	//    ref overrides its packed value on read, --prune removes the packed loose ref files
	//    and empty directories) and prints "vcs_pack_refs=ok refs=N pruned=P".
	//The worker owns no state of its own: it reads cwd/repo_dir/refs/commit/odb from the
	//Ccode_vcs argument exactly like the pre-split command bodies did, so no sync_repo
	//publication is needed and the command layer only forwards.
	//missing behavior: branch rename (-m/-M), upstream/tracking configuration and the
	//pattern/filter options (-l/--contains/--merged) are not implemented; a tag can only
	//point at a commit (a tree/blob tag is refused by resolve_commit) and tag -d appends no
	//HEAD reflog entry; pack-refs has no --all/--no-prune and its packed-refs delete is not
	//protected by a cross-process lock against a concurrent pack-refs.
	class Ccode_vcs_branch : public Object
	{
	public:
		Ccode_vcs_branch();
		~Ccode_vcs_branch();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_branch); }
	public://sub commands (wrapped by Ccode_vcs::cmd_branch/cmd_tag/cmd_pack_refs)
		int cmd_branch(std::vector<std::string> &args, Ccode_vcs &vcs);//branch [<name> [<rev>]] | branch -d|-D <name>
		int cmd_tag(std::vector<std::string> &args, Ccode_vcs &vcs);//tag [<name> [<rev>]] [-m <message>] | tag -d <name>
		int cmd_pack_refs(std::vector<std::string> &args, Ccode_vcs &vcs);//pack-refs [--prune]
	};
}

using namespace n_code_vcs;

#endif
