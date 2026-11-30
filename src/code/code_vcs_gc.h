#ifndef CODE_VCS_GC_H
#define CODE_VCS_GC_H

#include "object/object.h"
#include "code_vcs_odb.h"
#include "code_vcs_refs.h"
#include <map>
#include <string>
#include <vector>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the gc sub command entry point

	//Ccode_vcs_gc: reachability walk and loose object prune of the vcs engine (P119).
	//roots: every ref under refs/heads, refs/tags (an annotated tag object is a root and
	//its "object" target is followed) and refs/remotes, the HEAD commit/blob, and the old
	//and new object names of every reflog line under <repo>/.code/logs/HEAD and
	//<repo>/.code/logs/refs/...
	//walk: commit => tree + parents, tree => blob/subtree entries, tag => target object,
	//blob => leaf; every visited object is marked reachable.
	//prune: a file <repo>/.code/objects/<2 hex>/<62 hex> whose object name is not marked
	//reachable is deleted (the empty fan directory is removed afterwards); files that do
	//not have an object name (leftover temporary files) are never touched. --dry-run walks
	//and reports but writes nothing.
	//P122 --pack: after the same reachable prune the remaining loose objects are handed to
	//the P121 Ccode_vcs_pack worker (cmd_pack --prune: they are appended to the cumulative
	//objects.pack/objects.pack.idx, then their loose files and the empty fan directories are
	//removed). The worker runs with stdout redirected to the null device so the command keeps
	//exactly one summary line: "vcs_gc=ok reachable=N pruned=M packed=K" where K counts the
	//loose objects written into the pack; "--pack --dry-run" writes nothing and reports the
	//would-be pruned and packed counts instead. Plain gc/--dry-run output is unchanged.
	//missing behavior: packed-only unreachable objects are not rewritten out of the pack (no
	//repack), no index roots (a blob staged but never committed is unreachable and pruned),
	//no age/grace period (git prune keeps recent unreachable objects), no fsck of reachable
	//objects, no gc lock, no fsck/packed refs, and the merge/cherry-pick/rebase state oids
	//are covered only through the reflogs and refs.
	class Ccode_vcs_gc : public Object
	{
	public:
		std::string cwd;//process working directory, published by Ccode_vcs
		std::string repo_root;//work tree that holds .code, published by Ccode_vcs
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
		Ccode_vcs_odb *odb;//object store owned by Ccode_vcs
		Ccode_vcs_refs *refs;//refs/HEAD/reflog layer owned by Ccode_vcs
	public:
		Ccode_vcs_gc();
		~Ccode_vcs_gc();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_gc); }
	public:
		int cmd_gc(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs gc [--dry-run] [--pack]
	};
}

using namespace n_code_vcs;

#endif
