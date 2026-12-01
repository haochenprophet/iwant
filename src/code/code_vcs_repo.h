#ifndef CODE_VCS_REPO_H
#define CODE_VCS_REPO_H

#include "object/object.h"
#include <map>
#include <string>
#include <vector>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the repository layer entry points

	//Ccode_vcs_repo: repository discovery/init/path publication worker of the vcs engine
	//(P135 split out of Ccode_vcs, which keeps the command dispatch and one line delegates):
	//  - repository discovery: find_repo searches cwd and its parents for a .code directory
	//    (every .code command uses it), find_index_repo accepts a plain git repository too
	//    (.git or .code) and is used by read-tree/ls-files only, so a .git index can be read
	//    without a .code store;
	//  - init [--bare] [dir]: argument parse, absolute/normalize against cwd, the .code
	//    skeleton through code_vcs_init_bare_repo (owned by the P118 remote worker, which is
	//    why init --bare creates the same layout a remote side needs), then repo_root/
	//    repo_dir publication. The two frozen output lines
	//    "vcs_init=ok repo=<root>[ bare=1]" stay byte identical;
	//  - path publication: sync_repo copies cwd/repo_root/repo_dir from Ccode_vcs into the
	//    odb/refs/index/tree/commit/merge/remote/gc/status/diff/pack/gitpack workers (moved
	//    verbatim from Ccode_vcs::sync_repo); Ccode_vcs calls it after the cwd/repo fields
	//    change, and the repo worker keeps a mirror of the same three fields;
	//  - read-tree [--index <path>] / ls-files [--stage]: option parse and index path
	//    resolution only (default .git/index first, then .code/index, through
	//    Ccode_vcs_index::default_index_path), the index bytes are read and listed by
	//    Ccode_vcs_index::read_index; read-tree falls back to find_index_repo, an explicit
	//    --index path is resolved against cwd. The printed lines are unchanged;
	//  - add_path: the repository rooted half of add - turn one argument into an absolute
	//    path against cwd, reject a missing path/symbolic link/outside-repository path/
	//    .code internals (a component walk rejects a symlinked parent too) and compute the
	//    '/'-separated repo relative path; the recursive directory/one file staging itself
	//    is delegated to Ccode_vcs_tree (walk_add/add_file).
	//The worker owns no state of its own: every repository path is read from and written to
	//the Ccode_vcs fields, so a command that does not run discovery sees the same values as
	//before the split. Nothing here writes a file except through the delegated init skeleton.
	//missing behavior: repository discovery is byte exact (no case folding, no .git inside a
	//work tree other than the index commands, no submodule/alternates lookup); init always
	//reports success for an existing .code skeleton; the index commands do not write the
	//index (no refresh/stat cache), do not accept a missing --index file and do not support
	//a .git index inside a .code work tree.
	class Ccode_vcs_repo : public Object
	{
	public:
		std::string cwd;//process working directory, mirrored from Ccode_vcs::cwd by sync_repo
		std::string repo_root;//work tree that holds .code, mirrored from Ccode_vcs::repo_root
		std::string repo_dir;//<repo_root>/.code, mirrored from Ccode_vcs::repo_dir
	public:
		Ccode_vcs_repo();
		~Ccode_vcs_repo();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_repo); }
	public://repository discovery and path publication
		bool find_repo(Ccode_vcs &vcs);//search cwd and its parents for a .code directory
		bool find_index_repo(Ccode_vcs &vcs);//search cwd and its parents for a .git or .code directory
		void sync_repo(Ccode_vcs &vcs);//publish cwd/repo_root/repo_dir to the vcs workers
	public://sub commands
		int cmd_init(std::vector<std::string> &args, Ccode_vcs &vcs);//init [--bare] [dir]
		int cmd_read_tree(std::vector<std::string> &args, Ccode_vcs &vcs);//read-tree [--index <path>]
		int cmd_ls_files(std::vector<std::string> &args, Ccode_vcs &vcs);//ls-files [--stage]
	public://repository rooted path helper of add
		int add_path(const std::string &arg, std::map<std::string, std::string> &changes,
			Ccode_vcs &vcs);//absolute -> repo relative path guard, staging via Ccode_vcs_tree
	};
}

using namespace n_code_vcs;

#endif
