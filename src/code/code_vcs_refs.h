#ifndef CODE_VCS_REFS_H
#define CODE_VCS_REFS_H

#include "code_vcs_odb.h"
#include <map>
#include <string>
#include <vector>

namespace n_code_vcs {

	//ref name rules shared with the command layer (HEAD is reserved, refs/ prefix required)
	bool code_vcs_is_valid_ref_name(const std::string &name);
	bool code_vcs_is_valid_short_ref_name(const std::string &prefix, const std::string &name);

	//one parsed reflog line "<old> <new> <ident>[\t<subject>]"; ident is the
	//"name <email> unix tz" text, message is the tab-separated subject (may be empty)
	struct code_vcs_reflog_entry
	{
		std::string old_sha;
		std::string new_sha;
		std::string ident;
		std::string message;
	};

	//default merge message from a branch/commit target (used when -m is omitted)
	std::string code_vcs_merge_message(const std::string &target, const std::string &oid);

	//P130: repository-path ref readers shared by the local refs layer and by the remote
	//protocol, which used to read a remote ref file with a bare loose-only fopen.
	//`repo_root` is the repository root that holds .code, or the .code directory itself
	//(the value code_vcs_remote_locate returns).
	//  - code_vcs_read_repo_ref: one full ref name -> lowercase oid; a loose
	//    <code>/refs/... file wins over the <code>/packed-refs entry (P129 format, '^'
	//    peeled lines are validated and dropped). A ref that is neither loose nor packed is
	//    "not found" (found=false, return 0); an unreadable or malformed store is an error.
	//  - code_vcs_list_repo_refs: every ref below `prefix` (e.g. "refs/heads") of the loose
	//    tree union the packed file, loose over packed, sorted by name (std::map order).
	//P130 keeps the two readers the single definition of the loose+packed merge order:
	//Ccode_vcs_refs::read_ref_value/list_refs/ref_exists delegate to them, and the remote
	//workers call them with the located remote code directory.
	int code_vcs_read_repo_ref(const std::string &repo_root, const std::string &ref_name,
		std::string &sha, bool &found);
	int code_vcs_list_repo_refs(const std::string &repo_root, const std::string &prefix,
		std::map<std::string, std::string> &refs);

	//Ccode_vcs_refs: repository ref layout and revision resolution of the vcs engine.
	//layout: <repo>/.code/refs/heads/<name>, <repo>/.code/refs/tags/<name> and the
	//<repo>/.code/HEAD file ("ref: refs/heads/master\n" or a bare oid when detached);
	//writes go through an exclusive "<path>.lock" + atomic rename and the reflogs under
	//<repo>/.code/logs/... are appended before the ref rename, so a failure keeps the old
	//value. P119 adds the read side of the reflogs (read_reflog) used by "vcs reflog" and
	//"vcs gc"; the on-disk line format is written by append_reflog and only parsed here.
	//P129 adds the "<repo>/.code/packed-refs" write and read side: pack_refs writes the git
	//style file (a "# pack-refs with: peeled fully-peeled sorted" header, one byte sorted
	//"<64 hex oid> <ref>" line per refs/heads/* and refs/tags/* ref, and a "^<peeled oid>"
	//line after an annotated tag when its tag object is still present) through a same
	//directory exclusive temporary file + atomic rename; with prune it removes the loose ref
	//files whose value is packed plus the empty ref directories. The read functions of this
	//class (read_packed_refs/read_ref_value and all of resolve_rev, read_head, ref_exists,
	//list_refs, resolve_checkout_target built on them) consult the packed file and let a
	//loose ref override the packed entry with the same name, exactly like git.
	//P130 exposes that merge as the free readers code_vcs_read_repo_ref/code_vcs_list_repo_refs
	//(repository path based, no Ccode_vcs_refs instance needed) and makes read_ref_value,
	//ref_exists, list_refs and walk_refs delegate to them, so the remote protocol and the
	//local layer can never drift apart on the loose-first/packed-fallback order.
	//P131 adds delete_ref: one ref is removed from both stores (the packed file is validated,
	//the target "<oid> <ref>" line plus the "^<peeled>" line after it are filtered out with
	//every other byte kept, and the result is written through the same exclusive temporary
	//file + atomic rename), the loose ref file is removed after the packed rewrite (so a
	//concurrent reader can not see the ref resurrect from packed-refs), and the empty parent
	//directories below refs/<category> plus the ref's own reflog file under logs/<ref_name>
	//are removed; a missing packed-refs only deletes the loose side, and a missing ref is
	//"not found" (found=false, return 0), not an error.
	//missing behavior: ref rename and remote refs are not here.
	class Ccode_vcs_refs : public Object
	{
	public:
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
		Ccode_vcs_odb *odb;//object store owned by Ccode_vcs
	public:
		Ccode_vcs_refs();
		~Ccode_vcs_refs();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_refs); }
	public:
		std::string ref_path(const std::string &ref_name) const;
		int resolve_rev(const std::string &rev, std::string &sha);
		int resolve_commit(const std::string &rev, std::string &oid);
		int read_head(std::string &ref_name, std::string &sha);
		int update_ref_atomic(const std::string &ref_name, const std::string &new_sha,
			const std::string &old_sha, const std::string &ident_line, const std::string &message);
		int append_reflog(const std::string &path, const std::string &old_sha,
			const std::string &new_sha, const std::string &ident_line, const std::string &message);
		int read_reflog(const std::string &path, std::vector<code_vcs_reflog_entry> &entries);
		bool ref_exists(const std::string &ref_name);
		int create_ref_locked(const std::string &ref_name, const std::string &sha);
		int write_head_atomic(const std::string &text);
		int read_packed_refs(std::map<std::string, std::string> &refs);//P129 .code/packed-refs parser
		int read_ref_value(const std::string &ref_name, std::string &sha, bool &found);//P129 loose then packed
		int pack_refs(bool prune, int &packed_count, int &pruned_count);//P129 "vcs pack-refs [--prune]"
		int delete_ref(const std::string &ref_name, bool &found);//P131 loose+packed delete
		int list_refs(const std::string &prefix, std::map<std::string, std::string> &refs);
		int walk_refs(const std::string &dir, const std::string &prefix,
			std::map<std::string, std::string> &refs, int depth);
		int peel_tag(const std::string &oid, std::string &peeled);
		int head_tree_files(std::map<std::string, std::string> &files);
		int resolve_checkout_target(const std::string &target, std::string &oid,
			std::string &branch, bool &detached);
	};
}

using namespace n_code_vcs;

#endif
