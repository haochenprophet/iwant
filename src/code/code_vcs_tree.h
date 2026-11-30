#ifndef CODE_VCS_TREE_H
#define CODE_VCS_TREE_H

#include "object/object.h"
#include "code_vcs_odb.h"
#include "code_vcs_refs.h"
#include "code_vcs_index.h"
#include <map>
#include <string>
#include <vector>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the checkout entry point

	//work tree / index path guards shared with the command layer (P115: moved out of
	//code_vcs.cpp so the tree worker and the command layer use one copy of the rules):
	//  - a flat index path is split into components (no empty/'.'/'..', <=255 bytes each,
	//    <=CODE_VCS_MAX_DEPTH components, <=CODE_VCS_MAX_PATH bytes in total);
	//  - .code internals are never materialized into the work tree;
	//  - a tree entry name may not smuggle a native separator (e.g. '\\' on Windows) into
	//    one component; such a tree is refused instead of escaping the work tree.
	bool code_vcs_path_split(const std::string &path, std::vector<std::string> &parts);
	bool code_vcs_is_repo_internal_path(const std::string &path);
	bool code_vcs_is_safe_worktree_path(const std::string &path);
	bool code_vcs_is_checkout_skipped_path(const std::string &path);
	int code_vcs_filter_tree_files(std::map<std::string, std::string> &files);

	//one serialized tree entry (built then sorted before writing the tree object)
	struct code_vcs_tree_entry
	{
		std::string mode;//"100644" regular file or "40000" directory
		std::string name;//single path component
		std::string oid;//64 hex object name of blob or subtree
	};

	//in-memory directory node: .code/index (flat) -> nested tree objects
	struct code_vcs_tree_node
	{
		std::map<std::string, std::string> files;//name -> blob oid
		std::map<std::string, code_vcs_tree_node> dirs;//name -> child node
	};

	//Ccode_vcs_tree: tree object build/serialization and the three representations of one
	//flattened tree map (P115 split out of Ccode_vcs):
	//  - flat path -> blob map => nested in-memory tree => payload entries sorted by git
	//    base_name_compare ("a.txt" < "a/" < "a0.txt") => one "tree" object in the odb;
	//  - the native text .code/index ("<sha> <path>" line per entry) is loaded into the same
	//    flat map and written back from it (the binary DIRC view stays Ccode_vcs_index);
	//  - the work tree maps to the flat map both ways: walk_worktree/walk_add hash files into
	//    blob oids, materialize_files writes a target map back (temporary + atomic rename,
	//    delete tracked files that left the tree) and rewrites .code/index;
	//  - checkout <branch|commit>, the command that materializes one commit tree, is delegated
	//    here as cmd_checkout; the P113 merge conflict writer keeps its own staging path.
	//missing behavior: executable-bit modes (always 100644), symlink/tree-mode variants and
	//conflict-stage writing are not modelled here; the work tree walk never enters .code.
	class Ccode_vcs_tree : public Object
	{
	public:
		std::string cwd;//process working directory, published by Ccode_vcs
		std::string repo_root;//work tree that holds .code, published by Ccode_vcs
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
		Ccode_vcs_odb *odb;//object store owned by Ccode_vcs
		Ccode_vcs_refs *refs;//refs/HEAD layer owned by Ccode_vcs
		Ccode_vcs_index *index;//binary index reader owned by Ccode_vcs
	public:
		Ccode_vcs_tree();
		~Ccode_vcs_tree();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_tree); }
	public://index and work tree
		int load_index(std::map<std::string, std::string> &index);//.code/index -> flat path/blob map
		int save_index(const std::map<std::string, std::string> &index);//flat map -> text L1 index
		int rel_from_root(const std::string &path, std::string &rel);//absolute path -> '/' relative
		int add_file(const std::string &full, const std::string &rel,
			std::map<std::string, std::string> &changes);//blob-store one work tree file
		int walk_add(const std::string &dir, const std::string &rel, int depth,
			std::map<std::string, std::string> &changes);//stage a whole work tree directory
		int walk_worktree(const std::string &dir, const std::string &rel, int depth,
			std::map<std::string, std::string> &files);//rel path -> blob sha, "" when unreadable
	public://tree objects
		int build_files_tree(const std::map<std::string, std::string> &files,
			code_vcs_tree_node &root, size_t &count);//flat path -> blob => nested tree nodes
		int build_index_tree(code_vcs_tree_node &root, size_t &files);//load_index + build_files_tree
		int write_tree_node(code_vcs_tree_node &node, size_t &trees, std::string &oid);//sorted payload
		int write_index_tree(std::string &oid, size_t &files);//.code/index => tree object
		int write_files_tree(const std::map<std::string, std::string> &files,
			std::string &oid, size_t &count);//write the tree objects of an arbitrary file map
	public://materialization
		int checkout_dirty(const std::map<std::string, std::string> &target_files, bool &dirty);
		int write_worktree_file(const std::string &full, const std::vector<unsigned char> &payload);
		int materialize_files(const std::map<std::string, std::string> &old_files,
			const std::map<std::string, std::string> &target_files);//work tree + .code/index
	public://sub command
		int cmd_checkout(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs checkout <branch|commit>
	};
}

using namespace n_code_vcs;

#endif
