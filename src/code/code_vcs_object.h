#ifndef CODE_VCS_OBJECT_H
#define CODE_VCS_OBJECT_H

#include "object/object.h"
#include <string>
#include <vector>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the object sub command entry points

	//Ccode_vcs_object: object read/write command entry layer of the vcs engine
	//(P138 split out of Ccode_vcs, which keeps three one line delegates):
	//  - hash-object [-w] <file>: read the file, build the raw blob object bytes
	//    "<type> <decimal size>\0<payload>" through Ccode_vcs_odb::build_blob, hash them
	//    through Ccode_vcs_odb::hash_blob and print "vcs_hash=ok sha256=<64 hex> stored=0|1";
	//    -w first requires a .code repository (Ccode_vcs::find_repo) and stores the raw object
	//    file through Ccode_vcs_odb::store_object. The oid, the stored bytes, the repository
	//    guard and the error/exit codes are byte identical to the pre-split command body;
	//  - cat-file -t|-p <rev>: resolve a full 64 hex object name (code_vcs_is_sha, lowered by
	//    code_vcs_lower) or any other revision through Ccode_vcs_refs::resolve_rev, read the
	//    raw object through Ccode_vcs_odb::read_object (loose object file first, P121
	//    objects.pack fallback inside the odb), parse the "<type> <decimal size>\0" header
	//    with code_vcs_parse_header and either print "vcs_type=<type>" (-t) or write the raw
	//    payload bytes to stdout in binary mode plus "vcs_cat=ok type=<type> size=<n>" to
	//    stderr (-p; on Windows stdout is switched to _O_BINARY first so a payload '\n' is
	//    not translated to CRLF);
	//  - write-tree: build and store the tree objects of the current .code/index through
	//    Ccode_vcs_tree::write_index_tree (nested directories included) and print
	//    "vcs_write_tree=ok tree=<oid> entries=<entry count>".
	//The worker owns no state of its own: it reads cwd/odb/refs/tree from the Ccode_vcs
	//argument and calls Ccode_vcs::find_repo exactly like the pre-split command bodies did,
	//so no sync_repo publication is needed.
	//missing behavior: hash-object always hashes one whole file as one blob (no --stdin, no
	//filters, no >64 MiB stream), cat-file only accepts -t/-p with one object name/revision
	//(no --batch/--batch-check, no pretty type/size output beyond the frozen lines) and
	//write-tree reads only the native text .code/index (executable-bit modes stay 100644 in
	//the .code store); all three keep the frozen output lines and exit codes.
	class Ccode_vcs_object : public Object
	{
	public:
		Ccode_vcs_object();
		~Ccode_vcs_object();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_object); }
	public://sub commands (wrapped by Ccode_vcs::cmd_hash_object/cmd_cat_file/cmd_write_tree)
		int cmd_hash_object(std::vector<std::string> &args, Ccode_vcs &vcs);//hash-object [-w] <file>
		int cmd_cat_file(std::vector<std::string> &args, Ccode_vcs &vcs);//cat-file -t|-p <sha>
		int cmd_write_tree(std::vector<std::string> &args, Ccode_vcs &vcs);//write-tree
	};
}

using namespace n_code_vcs;

#endif
