#ifndef CODE_VCS_SUBMODULE_H
#define CODE_VCS_SUBMODULE_H

#include "object/object.h"
#include "code_vcs_odb.h"
#include <string>
#include <vector>

#define CODE_VCS_SUBMODULE_MAX_FILE ((size_t)(4*1024*1024))//one .gitmodules file limit

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the submodule entry point

	//P146 placeholder convention shared by the whole vcs engine: a .code object name of 64
	//hex chars whose last 24 chars are '0' is the left aligned 20 byte git SHA-1 of a
	//mode 160000 gitlink (submodule), zero filled to the 32 byte .code object name slot.
	//The placeholder is not a content address (its last 96 bits are zero, a 2^-96 event);
	//import-git is its only writer and export-git recovers the original SHA-1 from it, so
	//this helper is the gitlink test wherever the flat .code model carries no tree mode
	//(checkout/flatten/index rewrites); a DIRC index keeps the real 0160000 mode instead.
	bool code_vcs_is_gitlink_oid(const std::string &oid);

	//Ccode_vcs_submodule: read-only submodule metadata worker (P147), the .gitmodules side
	//of the vcs engine. `vcs submodule` reads the work tree file <repo_root>/.gitmodules
	//(never the HEAD tree blob, the import map or the network) as a git config ini file and
	//prints the ordinary file order by path:
	//  vcs_submodule_line <name> <path> <url>    one line per [submodule "<name>"] section
	//  vcs_submodule=ok count=<N>                summary; a missing .gitmodules is count=0
	//A malformed file is "vcs_error: invalid .gitmodules: <detail>" and exit 1 (bad section
	//header, key outside a section, missing/empty/duplicate path or url, duplicate name,
	//invalid path). Other keys of a section (branch, update, shallow, ...) are ignored, so a
	//real .gitmodules stays readable; comments (#/;) and a UTF-8 BOM are accepted and the
	//file is capped at CODE_VCS_SUBMODULE_MAX_FILE (4 MiB).
	//The worker only needs the work tree root: cmd_submodule publishes cwd/repo_root/repo_dir
	//from the Ccode_vcs argument itself (find_index_repo accepts a .git or .code work tree
	//like read-tree/ls-files; sync_repo does not list this worker yet) and reads the file
	//through the shared odb pointer wired by Ccode_vcs::my_init. Nothing is written.
	//missing behavior: no recursive/initialized submodule status (no -/+/U prefix or target
	//oid column), no init/update/sync/foreach/add/absorb, no .gitmodules ownership or
	//gitlink mapping check, no include.path, no name/url unescaping beyond a fully quoted
	//value, and a name/path/url containing a space makes the space separated line ambiguous.
	class Ccode_vcs_submodule : public Object
	{
	public:
		std::string cwd;//process working directory, published by Ccode_vcs
		std::string repo_root;//work tree root (holds .gitmodules), published by Ccode_vcs
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
		Ccode_vcs_odb *odb;//object store owned by Ccode_vcs (file reader / path helpers)
	public:
		Ccode_vcs_submodule();
		~Ccode_vcs_submodule();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_submodule); }
	public://sub command
		int cmd_submodule(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs submodule
	};
}

using namespace n_code_vcs;

#endif
