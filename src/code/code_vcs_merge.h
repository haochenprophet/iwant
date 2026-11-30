#ifndef CODE_VCS_MERGE_H
#define CODE_VCS_MERGE_H

#include "object/object.h"
#include "code_vcs_odb.h"
#include "code_vcs_refs.h"
#include "code_vcs_index.h"
#include "code_vcs_tree.h"
#include "code_vcs_commit.h"
#include <map>
#include <string>
#include <vector>

#define CODE_VCS_MERGE_USAGE \
	"usage: merge <branch-or-oid> [--ff-only] [--no-ff] [-m <message>] [--no-markers] | merge --abort | merge --continue"
#define CODE_VCS_CHERRY_PICK_USAGE \
	"usage: cherry-pick <commit> [--no-commit] | cherry-pick --continue | cherry-pick --abort"
#define CODE_VCS_REBASE_USAGE \
	"usage: rebase <upstream> | rebase --continue | rebase --abort"
#define CODE_VCS_MERGE_MAX_LINES 20000//line cap of one three-way merge side
#define CODE_VCS_MERGE_MAX_CELLS 4000000//LCS table cap (base lines * side lines)
#define CODE_VCS_MERGE_MSG_FILE "MERGE_MSG"//<repo>/.code/MERGE_MSG holds the merge commit message
#define CODE_VCS_MERGE_NAME_FILE "MERGE_NAME"//<repo>/.code/MERGE_NAME holds the merge target name
#define CODE_VCS_MERGE_SHORT_OID 12//hex digits of the fallback "Merge <short oid>" label
#define CODE_VCS_MERGE_SIMPLIFY_GAP 3//git xdl_simplify_non_conflicts: gap <= 3 lines merges conflicts
#define CODE_VCS_MERGE_STYLE_ENV "VCS_MERGE_CONFLICT_STYLE"//marker style override (P116)
#define CODE_VCS_MERGE_STYLE_MERGE 0//P113 two way markers (default, byte for byte)
#define CODE_VCS_MERGE_STYLE_DIFF3 1//P116 git diff3 markers with the "||||||| base" section
//P117 cherry-pick/rebase state files under <repo>/.code:
//  CHERRY_PICK_HEAD  the source commit oid of a stopped cherry-pick
//  CHERRY_PICK_MSG   the message the continued cherry-pick commit would use
//  REBASE_HEAD       the source commit oid currently being replayed by a rebase
//  REBASE_UPSTREAM   the upstream commit oid the rebase replays onto
//  REBASE_TODO       the source oids still to replay, one per line (first = current)
//  ORIG_HEAD         the HEAD oid before the rebase started (rebase --abort target)
#define CODE_VCS_CHERRY_PICK_HEAD_FILE "CHERRY_PICK_HEAD"
#define CODE_VCS_CHERRY_PICK_MSG_FILE "CHERRY_PICK_MSG"
#define CODE_VCS_REBASE_HEAD_FILE "REBASE_HEAD"
#define CODE_VCS_REBASE_UPSTREAM_FILE "REBASE_UPSTREAM"
#define CODE_VCS_REBASE_TODO_FILE "REBASE_TODO"
#define CODE_VCS_ORIG_HEAD_FILE "ORIG_HEAD"
#define CODE_VCS_REBASE_MAX_COMMITS 10000//first-parent replay cap of one rebase
//conflict state kind: which operation state files conflict_state_write creates
#define CODE_VCS_CONFLICT_MERGE 0//MERGE_HEAD/MERGE_MSG/MERGE_NAME (P113/P114 merge)
#define CODE_VCS_CONFLICT_CHERRY_PICK 1//CHERRY_PICK_HEAD/CHERRY_PICK_MSG (P117)
#define CODE_VCS_CONFLICT_REBASE 2//REBASE_HEAD (P117; REBASE_TODO is written by the loop)

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the merge sub command entry

	//conflict marker style from VCS_MERGE_CONFLICT_STYLE: unset/"merge" is the P113 two
	//way style, "diff3" the P116 style; 0 ok, 1 unknown value (error text already printed)
	int code_vcs_merge_conflict_style(int &style);

	//git two-letter status code of one unmerged index path from its stage bitmask
	//(bit 1 = base stage 1, bit 2 = ours stage 2, bit 3 = theirs stage 3): stage 2+3
	//is UU (both modified) or AA (both added: no base), stage 2 only is UD (deleted by
	//them), stage 3 only is DU (deleted by us); the merge writer never stages a lone
	//side without a base, so that case stays a defensive UU
	std::string code_vcs_conflict_code(unsigned int stages);

	//P117 operation state: cherry-pick and rebase are refused while another operation
	//is in progress and commit/checkout are refused while one of these is in progress
	bool code_vcs_cherry_pick_in_progress(const std::string &repo_dir);
	bool code_vcs_rebase_in_progress(const std::string &repo_dir);

	//Ccode_vcs_merge: three-way merge engine of the vcs engine (P116 split out of
	//Ccode_vcs, which keeps the command dispatch and the index/tree/commit/refs workers):
	//  - the P110 clean/conflict line merge (LCS with the oversized-file prefix/suffix
	//    fallback) that decides whether three blob payloads have a clean result;
	//  - the P113 marker engine, a port of git xdiff's xdl_do_merge: non-conflicting
	//    hunks stay merged and each conflicting hunk becomes a marker block. The two way
	//    "merge" style stays at XDL_MERGE_ZEALOUS (conflict refinement + hunk
	//    simplification, P113 byte for byte); the P116 "diff3" style drops the level to
	//    XDL_MERGE_EAGER exactly like git xdl_do_merge does for XDL_MERGE_DIFF3, i.e. no
	//    refinement and no simplification, and prints the base preimage between the ours
	//    block and the ======= divider: "<<<<<<< ours" / ours / "||||||| base" / base /
	//    "=======" / theirs / ">>>>>>> <label>" with LF marker lines;
	//  - the P113/P114 conflict state: marker files written into the work tree, stage
	//    1/2/3 entries in a binary DIRC v2 .code/index, MERGE_HEAD/MERGE_MSG/MERGE_NAME
	//    (so merge --abort can restore the pre-merge state and merge --continue finish);
	//  - merge --abort (HEAD tree back into work tree/index, drop the state) and
	//    merge --continue (stage-0 index => tree + two parent commit + ref/reflog);
	//  - the merge sub command cmd_merge, called by Ccode_vcs::cmd_merge.
	//P117 adds the pick engine on top of the same file/line merge:
	//  - cherry-pick <commit> [--no-commit]: three-way merge with base = first parent of
	//    the picked commit, ours = HEAD tree and theirs = the picked tree. Clean commits
	//    the merged tree (parent = HEAD, author copied from the picked commit, committer =
	//    the local identity) and moves the current ref/HEAD atomically with a reflog;
	//    --no-commit only stages the merged result (stage 0 index + work tree); a
	//    conflict writes markers/stages/CHERRY_PICK_HEAD/CHERRY_PICK_MSG and stops;
	//    --continue commits the resolved stage-0 index (author/message from
	//    CHERRY_PICK_HEAD) and --abort restores the HEAD tree into work tree/index;
	//  - rebase <upstream>: up-to-date when upstream is reachable from HEAD, fast-forward
	//    when HEAD is reachable from upstream, otherwise the first-parent commits of HEAD
	//    after the merge base are replayed oldest first with the cherry-pick engine onto
	//    upstream (each step writes REBASE_HEAD/REBASE_TODO, moves the ref and records
	//    ORIG_HEAD/REBASE_UPSTREAM); a conflict stops at the offending commit, and
	//    --continue resumes after the resolved index, --abort restores ORIG_HEAD;
	//  - current branch ref updates go through update_ref_atomic (reflog included), so a
	//    failed write never leaves a partially moved branch.
	//The marker style is taken from VCS_MERGE_CONFLICT_STYLE (unset/"merge"/"diff3");
	//an unknown value is refused so a typo never silently changes the conflict format.
	//missing behavior: CRLF conflict markers (git copies the CRLF style into the marker
	//lines, this engine always writes LF), binary conflict markers (ours is left in the
	//work tree), merge strategies other than the default (no favor/--ours/--theirs),
	//MERGE_MODE, interactive rebase, rebase --onto/--autosquash/--autostash and empty
	//commit skipping.
	class Ccode_vcs_merge : public Object
	{
	public:
		std::string cwd;//process working directory, published by Ccode_vcs
		std::string repo_root;//work tree that holds .code, published by Ccode_vcs
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
		Ccode_vcs_odb *odb;//object store owned by Ccode_vcs
		Ccode_vcs_refs *refs;//refs/HEAD layer owned by Ccode_vcs
		Ccode_vcs_index *index;//binary index reader/writer owned by Ccode_vcs
		Ccode_vcs_tree *tree;//tree/work tree materializer owned by Ccode_vcs
		Ccode_vcs_commit *commit;//commit identity/payload/parent chain owned by Ccode_vcs
	public:
		Ccode_vcs_merge();
		~Ccode_vcs_merge();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_merge); }
	public://merge engine
		int merge_file_content(const std::string &base_oid, bool base_present,
			const std::string &ours_oid, bool ours_present,
			const std::string &theirs_oid, bool theirs_present,
			std::string &result_oid, bool &result_present, bool &conflict);
		int merge_files(const std::map<std::string, std::string> &base_files,
			const std::map<std::string, std::string> &ours_files,
			const std::map<std::string, std::string> &theirs_files,
			std::map<std::string, std::string> &result_files,
			std::vector<std::string> &conflicts);
	public://merge conflict state
		int conflict_state_write(const std::map<std::string, std::string> &base_files,
			const std::map<std::string, std::string> &ours_files,
			const std::map<std::string, std::string> &theirs_files,
			const std::map<std::string, std::string> &clean_files,
			const std::vector<std::string> &conflicts,
			const std::string &target_oid, const std::string &target,
			const std::string &message, int style, int kind);//markers + stages + state files
		int merge_conflict_state(const std::map<std::string, std::string> &base_files,
			const std::map<std::string, std::string> &ours_files,
			const std::map<std::string, std::string> &theirs_files,
			const std::map<std::string, std::string> &clean_files,
			const std::vector<std::string> &conflicts,
			const std::string &target_oid, const std::string &target,
			const std::string &message, int style);//markers + stages + MERGE_* state
		int merge_abort();//restore the HEAD tree into work tree/index, drop the merge state
		int merge_continue(Ccode_vcs &vcs);//resolved index => tree + two-parent commit + ref cleanup
	public://sub command
		int cmd_merge(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs merge ...
	public://cherry-pick and rebase sub commands (P117)
		int cmd_cherry_pick(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs cherry-pick ...
		int cmd_rebase(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs rebase ...
	};
}

using namespace n_code_vcs;

#endif
