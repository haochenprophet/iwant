#ifndef CODE_VCS_GITFMT_H
#define CODE_VCS_GITFMT_H

#include "object/object.h"
#include "code_vcs_odb.h"
#include "code_vcs_refs.h"

#include <map>
#include <string>
#include <vector>

//P172: the git style print layer. The machine readable "vcs_*" lines stay the contract of the
//validation suites; this worker runs the same command while capturing its stdout and renders a
//git-like text from the captured data. The independent code_vcs.exe enables it by default,
//the validation harness keeps it off (Ccode_vcs::gitfmt.enabled).
namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the render entry points

	class Ccode_vcs_gitfmt : public Object
	{
	public:
		bool enabled;//render git style text instead of the machine lines
		unsigned int abbrev;//abbreviated object name length shown to the user
		std::string cwd;//published by Ccode_vcs
		std::string repo_root;
		std::string repo_dir;
		Ccode_vcs_odb *odb;//shared workers owned by Ccode_vcs
		Ccode_vcs_refs *refs;
	public:
		Ccode_vcs_gitfmt();
		~Ccode_vcs_gitfmt();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_gitfmt); }
	public://P172 batch: init/add/commit/status/diff
		int git_init(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_add(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_commit(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_status(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_diff(std::vector<std::string> &args, Ccode_vcs &vcs);
		//P173 batch: log/branch/tag/rev-list
		int git_log(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_branch(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_tag(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_rev_list(std::vector<std::string> &args, Ccode_vcs &vcs);
		//P174 batch: checkout/merge/cherry-pick/rebase
		int git_checkout(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_merge(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_cherry_pick(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_rebase(std::vector<std::string> &args, Ccode_vcs &vcs);
		//P175 batch: remote/fetch/push/clone/reflog/reset
		int git_remote(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_fetch(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_push(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_clone(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_reflog(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_reset(std::vector<std::string> &args, Ccode_vcs &vcs);
		//P176 batch: hash-object/cat-file/rev-parse/ls-files/read-tree/write-tree
		int git_hash_object(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_cat_file(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_rev_parse(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_ls_files(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_read_tree(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_write_tree(std::vector<std::string> &args, Ccode_vcs &vcs);
		//P177 batch: gc/pack/unpack/verify/repack/pack-refs/submodule + help
		int git_gc(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_pack(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_unpack(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_verify(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_repack(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_pack_refs(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_submodule(std::vector<std::string> &args, Ccode_vcs &vcs);
		int git_help(Ccode_vcs &vcs);
	private:
		int stderr_begin(int &saved_fd);
		void stderr_end(int saved_fd);
	public://shared helpers for the later command batches
		int capture_begin(std::string &path, int &saved_fd);
		int capture_end(int saved_fd, const std::string &path, std::string &out);
		void capture_discard(int saved_fd, const std::string &path);
		std::string abbrev_oid(const std::string &oid) const;
		std::string gitfmt_subject_of(Ccode_vcs &vcs, const std::string &oid);
		std::string gitfmt_remote_url(const std::string &name);
		bool read_head_branch(std::string &branch, bool &unborn) const;
	};
}

using namespace n_code_vcs;

#endif
