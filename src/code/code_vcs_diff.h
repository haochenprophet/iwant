#ifndef CODE_VCS_DIFF_H
#define CODE_VCS_DIFF_H

#include "object/object.h"
#include "code_vcs_odb.h"
#include "code_vcs_refs.h"
#include "code_vcs_tree.h"
#include <string>
#include <vector>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the diff sub command entry point

	//Ccode_vcs_diff: line diff writer of the vcs engine (P120 split out of Ccode_vcs, which
	//keeps the thin cmd_diff entry point). "diff" compares the work tree with .code/index
	//and "diff --cached" compares the index with the HEAD commit tree; a path whose two blob
	//oids are equal is skipped, a binary or larger than 16 MiB side is skipped and counted,
	//and every changed text file prints one simplified unified block:
	//  "--- a/<path>" / "+++ b/<path>" / "@@ -<old>,<n> +<new>,<m> @@" then at most 100 '-'
	//lines (old side) followed by at most 100 '+' lines (new side) - the 200 changed line per
	//file cap - after trimming the common prefix/suffix lines, and finally the summary
	//"vcs_diff=ok files=N added=A removed=R skipped=S" (added/removed count the changed lines
	//before the per-side output cap, not the printed lines).
	//The worker reads the repository through the components owned by Ccode_vcs (odb, refs,
	//tree) and receives cwd/repo_root/repo_dir from Ccode_vcs::sync_repo.
	//missing behavior: no real hunk splitting and no context lines around a change (one hunk
	//per file, all removed lines before all added lines), no rename detection, no diff of
	//untracked files (they are not in the index and are never walked), no color/word diff
	//and no mode-bit change reporting (the engine only knows 100644).
	class Ccode_vcs_diff : public Object
	{
	public:
		std::string cwd;//process working directory, published by Ccode_vcs
		std::string repo_root;//work tree that holds .code, published by Ccode_vcs
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
		Ccode_vcs_odb *odb;//object store owned by Ccode_vcs
		Ccode_vcs_refs *refs;//refs/HEAD layer owned by Ccode_vcs
		Ccode_vcs_tree *tree;//tree/work tree walker owned by Ccode_vcs
	public:
		Ccode_vcs_diff();
		~Ccode_vcs_diff();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_diff); }
	public://sub command
		int cmd_diff(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs diff [--cached]
	};
}

using namespace n_code_vcs;

#endif
