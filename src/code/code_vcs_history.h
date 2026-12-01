#ifndef CODE_VCS_HISTORY_H
#define CODE_VCS_HISTORY_H

#include "object/object.h"
#include <string>
#include <vector>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the reflog/reset entry points

	//Ccode_vcs_history: reflog/reset command layer of the vcs engine (P140 split out of
	//Ccode_vcs, which keeps two one line delegates):
	//  - reflog [show] [--limit N]: print the reflog lines of .code/logs/HEAD (falling
	//    back to / supplemented by the current branch reflog in
	//    .code/logs/refs/heads/<b>) as "vcs_reflog_line <old> <new> <ident> [<msg>]"
	//    through Ccode_vcs_refs::read_head/read_reflog; the HEAD reflog is the primary
	//    source, a branch reflog only supplies lines the HEAD reflog does not hold
	//    (deduplicated by the old/new/ident/subject key), --limit keeps the newest N
	//    entries and "vcs_reflog=ok entries=N" counts the printed lines; a missing or
	//    empty reflog is "no reflog entries" (exit 1) and read_reflog skips a malformed
	//    line;
	//  - reset [--soft|--mixed|--hard] [<rev>]: move the current branch ref (or a
	//    detached HEAD) to <rev> (default HEAD) through Ccode_vcs_refs::update_ref_atomic
	//    with the reflog message "reset: moving to <rev>"; --soft only moves the ref,
	//    --mixed also rewrites .code/index from the target tree (stage 0, L1 text index)
	//    through Ccode_vcs_tree::save_index, --hard also materializes the target tree
	//    into the work tree through Ccode_vcs_tree::materialize_files, overwriting
	//    uncommitted changes and deleting the old tracked files that left the tree
	//    (untracked files stay, like git reset --hard). The ref moves last, so a failed
	//    index/work tree write leaves the old ref; reset is refused (exit 1) while
	//    MERGE_HEAD, CHERRY_PICK_HEAD or REBASE_HEAD exists and an unknown revision
	//    fails before the first write. The frozen line is
	//    "vcs_reset=ok mode=<soft|mixed|hard> target=<oid> from=<oid|->".
	//The worker owns no state of its own: it reads cwd/repo_dir/refs/odb/commit/tree from
	//the Ccode_vcs argument exactly like the pre-split command bodies did, so no
	//sync_repo publication is needed and the command layer only forwards.
	//missing behavior: reflog show takes no ref argument (HEAD and the current branch
	//only), has no --oneline/--date/--format, no expiry and does not create a reflog on
	//demand; reset has no --keep/--merge/--patch, no pathspec form and no ORIG_HEAD write
	//(only the reflog line records the old value), and the --hard materialization does not
	//restore executable bits (100644 only).
	class Ccode_vcs_history : public Object
	{
	public:
		Ccode_vcs_history();
		~Ccode_vcs_history();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_history); }
	public://sub commands (wrapped by Ccode_vcs::cmd_reflog/cmd_reset)
		int cmd_reflog(std::vector<std::string> &args, Ccode_vcs &vcs);//reflog [show] [--limit N]
		int cmd_reset(std::vector<std::string> &args, Ccode_vcs &vcs);//reset [--soft|--mixed|--hard] [<rev>]
	};
}

using namespace n_code_vcs;

#endif
