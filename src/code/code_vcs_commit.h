#ifndef CODE_VCS_COMMIT_H
#define CODE_VCS_COMMIT_H

#include "object/object.h"
#include "code_vcs_odb.h"
#include <map>
#include <string>
#include <vector>

#define CODE_VCS_MAX_MESSAGE ((size_t)(1024*1024))//commit message limit
#define CODE_VCS_MERGE_HEAD_FILE "MERGE_HEAD"//<repo>/.code/MERGE_HEAD holds the target commit oid

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the sub command entry points

	//path of the P113 merge state file: <repo>/.code/MERGE_HEAD holds the target commit oid
	std::string code_vcs_merge_head_path(const std::string &repo_dir);
	//true while a conflicted merge waits for "merge --continue" or "merge --abort"
	//(P115 guard: commit and checkout are refused while this is true)
	bool code_vcs_merge_in_progress(const std::string &repo_dir);

	//Ccode_vcs_commit: commit object layer and history commands of the vcs engine
	//(P115 split out of Ccode_vcs):
	//  - commit payload build/parse/read delegate to Ccode_vcs_odb, which keeps the object
	//    bytes and the payload grammar; this class owns the commit identity/time priority
	//    (--author/--date > VCS_AUTHOR_NAME/EMAIL/DATE env > "iwant <iwant@localhost>
	//    1700000000 +0800") and the commit-level commands;
	//  - parent chain traversal: collect_ancestors (all parents, BFS, self included) and
	//    find_merge_base (first chain commit of ours reachable from theirs) used by merge;
	//  - the history commands log/rev-list and commit itself are implemented here and called
	//    by Ccode_vcs through thin wrappers, so the command object keeps the dispatch only.
	//missing behavior: no commit graph/date ordered walk, no reflog read, no rebase or
	//cherry-pick; "commit" is refused while .code/MERGE_HEAD exists (finish with merge
	//--continue or cancel with merge --abort) and no merge commit is created from an
	//unresolved index (that is merge --continue's job).
	class Ccode_vcs_commit : public Object
	{
	public:
		std::string cwd;//process working directory, published by Ccode_vcs
		std::string repo_root;//work tree that holds .code, published by Ccode_vcs
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
		Ccode_vcs_odb *odb;//object store owned by Ccode_vcs
	public:
		Ccode_vcs_commit();
		~Ccode_vcs_commit();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_commit); }
	public://commit identity and payload (payload bytes stay in the odb)
		int read_ident(const std::string &author_arg, const std::string &date_arg,
			code_vcs_ident &ident);
		int parse_commit(const std::string &oid, const std::vector<unsigned char> &payload,
			code_vcs_commit &commit);//delegates Ccode_vcs_odb::parse_commit
		int read_commit_files(const std::string &commit_oid,
			std::map<std::string, std::string> &files);//delegates Ccode_vcs_odb::read_commit_files
		int build_commit_payload(const std::string &tree, const std::vector<std::string> &parents,
			const code_vcs_ident &ident, const std::string &message,
			std::vector<unsigned char> &payload);//delegates Ccode_vcs_odb::build_commit_payload
	public://parent chain traversal
		int collect_ancestors(const std::string &commit_oid,
			std::map<std::string, char> &ancestors);//reachable commits, self included
		int find_merge_base(const std::string &ours,
			const std::map<std::string, char> &theirs_ancestors, std::string &base);//first-parent chain
	public://sub commands (wrapped by Ccode_vcs::cmd_commit/cmd_log/cmd_rev_list)
		int cmd_commit(std::vector<std::string> &args, Ccode_vcs &vcs);
		int cmd_log(std::vector<std::string> &args, Ccode_vcs &vcs);
		int cmd_rev_list(std::vector<std::string> &args, Ccode_vcs &vcs);
	};
}

using namespace n_code_vcs;

#endif
