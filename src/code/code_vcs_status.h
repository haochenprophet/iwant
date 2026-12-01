#ifndef CODE_VCS_STATUS_H
#define CODE_VCS_STATUS_H

#include "object/object.h"
#include "code_vcs_odb.h"
#include "code_vcs_refs.h"
#include "code_vcs_index.h"
#include "code_vcs_tree.h"
#include <map>
#include <string>
#include <vector>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the status sub command entry point

	//Ccode_vcs_status: work tree/index/HEAD status and merge-stage (conflict code) worker of
	//the vcs engine (P120 split out of Ccode_vcs, which keeps the command dispatch and the
	//thin cmd_status entry point):
	//  - status [--short]: legacy mode. Ccode_vcs_tree::load_index gives the tracked path ->
	//    blob map, walk_status visits the whole work tree, hashes every file through the odb
	//    and reports "??" untracked / "M" modified files plus the summary line
	//    "vcs_status=ok untracked=N modified=N";
	//  - status --porcelain: three-way comparison of the HEAD commit tree (refs worker), the
	//    .code/index (tree worker load_index) and the work tree (tree worker walk_worktree).
	//    One "vcs_status_line <XY> <path>" per changed path: 'A'/'M'/'D' index vs HEAD,
	//    'M'/'D' work tree vs index, '_' for an empty column, "??" for untracked; an
	//    unmerged path (index stage 1/2/3) prints the git conflict code UU (both modified),
	//    AA (both added), DU (deleted by us) or UD (deleted by them) and is counted in the
	//    "conflicts=<n>" summary field, which is appended only when n > 0 so the
	//    conflict-free summary stays byte-identical;
	//  - merge stage state: merge_index_stages reads the stage 1/2/3 bitmask of every
	//    unmerged index path (Ccode_vcs_merge uses it for the --continue guards), and
	//    save_add_index applies the stage-0 entries of one add while keeping the other
	//    paths' stages (binary DIRC v2 index) or writes the text L1 index again once the
	//    last conflict is resolved, so merge --continue sees what add left.
	//The worker reads the repository through the components owned by Ccode_vcs (odb, refs,
	//index, tree) and receives cwd/repo_root/repo_dir from Ccode_vcs::sync_repo; nothing is
	//written outside the index paths of save_add_index.
	//missing behavior: the legacy mode reports untracked/modified only (a tracked file
	//deleted from the work tree is not reported there), there is no stat cache shortcut
	//(every work tree file is read and hashed) and no rename detection; the three-way
	//porcelain mode does report a mode 0160000 gitlink (P147: the submodule path itself is
	//never hashed, a materialized directory is clean and an uninitialized one is "_M"), but
	//the recursive submodule state (dirty target, "-"/"+"/"U" prefix, oid column) and the
	//legacy --short walk's gitlink handling (it still recurses into a materialized
	//submodule directory) stay unimplemented; the conflict code text itself stays
	//code_vcs_conflict_code in Ccode_vcs_merge, only the stage reader and the porcelain
	//conflict bookkeeping live here.
	class Ccode_vcs_status : public Object
	{
	public:
		std::string cwd;//process working directory, published by Ccode_vcs
		std::string repo_root;//work tree that holds .code, published by Ccode_vcs
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
		Ccode_vcs_odb *odb;//object store owned by Ccode_vcs
		Ccode_vcs_refs *refs;//refs/HEAD layer owned by Ccode_vcs
		Ccode_vcs_index *index;//binary index reader/writer owned by Ccode_vcs
		Ccode_vcs_tree *tree;//tree/work tree walker owned by Ccode_vcs
	public:
		Ccode_vcs_status();
		~Ccode_vcs_status();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_status); }
	public://sub command
		int cmd_status(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs status [--short|--porcelain]
	public://status computation
		int status_porcelain();//three-way HEAD/index/work tree status as XY lines
		int walk_status(const std::string &dir, const std::string &rel, int depth,
			std::map<std::string, std::string> &index, std::map<std::string, std::string> &hits,
			int &untracked, int &modified);//legacy work tree walk of status [--short]
	public://merge stage state
		int merge_index_stages(std::map<std::string, unsigned int> &stages);//path -> 1<<stage
		int save_add_index(std::map<std::string, std::string> &index,
			const std::map<std::string, std::string> &changes);//stage an add, keep other stages
	};
}

using namespace n_code_vcs;

#endif
