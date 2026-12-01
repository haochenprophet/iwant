#ifndef CODE_VCS_REV_H
#define CODE_VCS_REV_H

#include "object/object.h"
#include <string>
#include <vector>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the revision sub command entry points

	//Ccode_vcs_rev: revision resolution and history command layer of the vcs engine
	//(P137 split out of Ccode_vcs, which keeps three one line delegates):
	//  - rev-parse <rev>: argument check, trim and the frozen "vcs_rev=<oid>" line; the
	//    revision grammar itself stays in Ccode_vcs_refs::resolve_rev (HEAD or a detached
	//    HEAD oid, a full 64 hex object name, an explicit refs/... name, or a short name
	//    without '/' taken as refs/heads/<name>), so rev-parse prints exactly what the ref
	//    layer resolved and rejects everything else with "unknown revision: <rev>";
	//  - log and rev-list: the first-parent commit walk, the commit payload parse and the
	//    --max-count parsing live in the P115 Ccode_vcs_commit worker (cmd_log /
	//    cmd_rev_list); this worker only forwards to it, so the walk exists once and the
	//    command object dispatches the history group through one component.
	//The worker owns no state of its own: it reads cwd/repo_dir/refs/commit from the
	//Ccode_vcs argument exactly like the pre-split command bodies did, so no sync_repo
	//publication is needed.
	//missing behavior: no abbreviated/short oid resolution (an object name must be all 64
	//hex digits), no short tag name fallback and no tag peeling in rev-parse (a tag must be
	//spelled refs/tags/<name>; the ref value, tag object oid for an annotated tag, is what
	//gets printed), no revision ranges or ^rev exclusion, no --all/--parents/--format and
	//no date/graph ordered walk (log and rev-list stay first-parent only).
	class Ccode_vcs_rev : public Object
	{
	public:
		Ccode_vcs_rev();
		~Ccode_vcs_rev();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_rev); }
	public://sub commands (wrapped by Ccode_vcs::cmd_rev_parse/cmd_log/cmd_rev_list)
		int cmd_rev_parse(std::vector<std::string> &args, Ccode_vcs &vcs);//rev-parse <rev>
		int cmd_log(std::vector<std::string> &args, Ccode_vcs &vcs);//log (thin: Ccode_vcs_commit)
		int cmd_rev_list(std::vector<std::string> &args, Ccode_vcs &vcs);//rev-list [--max-count N] (thin: Ccode_vcs_commit)
	};
}

using namespace n_code_vcs;

#endif
