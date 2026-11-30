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

	//Ccode_vcs_refs: repository ref layout and revision resolution of the vcs engine.
	//layout: <repo>/.code/refs/heads/<name>, <repo>/.code/refs/tags/<name> and the
	//<repo>/.code/HEAD file ("ref: refs/heads/master\n" or a bare oid when detached);
	//writes go through an exclusive "<path>.lock" + atomic rename and the reflogs under
	//<repo>/.code/logs/... are appended before the ref rename, so a failure keeps the old
	//value. P119 adds the read side of the reflogs (read_reflog) used by "vcs reflog" and
	//"vcs gc"; the on-disk line format is written by append_reflog and only parsed here.
	//missing behavior: packed-refs, ref delete/rename and remote refs are not here.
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
