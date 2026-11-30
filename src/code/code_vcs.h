#ifndef CODE_VCS_H
#define CODE_VCS_H

#include "object/object.h"
#include "code_vcs_odb.h"
#include "code_vcs_refs.h"
#include "code_vcs_index.h"
#include <map>
#include <string>
#include <vector>

namespace n_code_vcs {

	struct code_vcs_tree_node;

	//Ccode_vcs: content-addressed object store engine (git-like) + CLI worker.
	//repository layout:
	//  <repo>/.code/objects/<sha[0:2]>/<sha[2:]>  object raw bytes "<type> <size>\0<payload>"
	//  <repo>/.code/refs/heads/<name>             ref file, text sha256 (64 lowercase hex)
	//  <repo>/.code/refs/tags/<name>              annotated tag: tag object oid, lightweight: commit oid
	//  <repo>/.code/HEAD                          "ref: refs/heads/master\n" (or a bare oid when detached)
	//  <repo>/.code/index                         text lines "<sha256> <path>" (path uses '/')
	//  <repo>/.code/logs/HEAD                     reflog: "<old> <new> <ident>[\t<subject>]"
	//  <repo>/.code/logs/refs/heads/<name>        reflog of a branch
	//object model (payload/oid level follows git sha256, storage does not):
	//  - object = "<type> <decimal size>\0<payload>", oid = SHA-256 over those bytes;
	//  - tree payload: per entry "<mode> <name>\0<raw 32-byte oid>", file mode "100644",
	//    directory mode "40000"; entries ordered by git base_name_compare (a directory name
	//    participates as "<name>/": "a.txt" < "a/" < "a0.txt");
	//  - commit payload: "tree <oid>\n" + "parent <oid>\n" per parent
	//    + "author <name> <email> <unix> <tz>\n" + "committer ...\n" + "\n" + message
	//    (message gets exactly one trailing '\n'; an empty message ends at the blank line);
	//  - identity/time priority: --author/--date argument > VCS_AUTHOR_NAME/EMAIL/DATE env >
	//    "iwant <iwant@localhost> 1700000000 +0800"; the same value is used for author and
	//    committer, so the same tree/parent/message/identity always produces the same oid.
	//Round 2 scope: write-tree, add, commit (-m/-a, atomic ref lock+rename, reflog), log,
	//cat-file for tree/commit. Round 3 scope: status --porcelain (three-way HEAD/index/work
	//tree as two XY columns), diff [--cached] (simplified unified line diff with a 200 line
	//per file cap), rev-list [--max-count N] (first-parent walk from HEAD). Round 4 scope:
	//branch (list refs/heads with a " *" marker on the current branch; create a branch at
	//HEAD or <rev> through ref lock+rename), tag (list refs/tags, create lightweight tags
	//and annotated "tag" objects whose bytes match git sha256; listing peels a tag to its
	//commit), checkout <branch|commit> (materialize the commit tree into the work tree,
	//rewrite .code/index and atomically switch HEAD; refused when tracked files have
	//uncommitted changes). Legacy status output (summary + ??/M lines) stays byte-identical.
	//Round 5 scope: merge <branch|oid> [--ff-only] [--no-ff] [-m <msg>]
	//(target already reachable from HEAD => up-to-date; HEAD reachable from target =>
	//fast-forward through the checkout kernel without a commit; otherwise a three-way
	//content merge against the merge base found on the first-parent chain of HEAD; clean
	//=> tree + two-parent commit (parents ours,theirs) + atomic ref update + work tree/
	//index materialize + reflog; conflict => no commit/ref write, work tree and index keep
	//ours and no conflict markers are written, exit 1).
	//P111 split: the object store lives in Ccode_vcs_odb (object bytes/oid/file helpers) and
	//the refs/HEAD/revision layer in Ccode_vcs_refs (ref paths, lock+rename, reflog); this
	//class keeps the command layer (cmd_*, run/help, index, tree write, checkout/merge).
	//P112: read-tree and ls-files read a foreign git index through Ccode_vcs_index (binary
	//DIRC v2/v3 with sha1/sha256 autodetect, or the native text .code/index); the walk
	//uses an index-aware repository finder that accepts .git as well as .code.
	//P113: merge conflicts now leave a recoverable state (default mode): the work tree
	//gets git style 2-way conflict markers ("<<<<<<< ours" / "=======" / ">>>>>>> <target>",
	//LF line endings, no diff3 base section), .code/index is rewritten as a binary DIRC v2
	//with stage 1 (base) / 2 (ours) / 3 (theirs) entries, and .code/MERGE_HEAD holds the
	//target commit oid; "merge --abort" restores the HEAD tree into work tree and index
	//(L1 text index again) and removes the merge state. "merge --no-markers" keeps the
	//P110 whole-refusal behavior (no work tree/index/ref/MERGE_HEAD write, only the
	//conflict lines).
	//P114: the conflict state also writes .code/MERGE_MSG (the message the merge would
	//commit) and .code/MERGE_NAME (the target argument); "merge --continue" refuses while
	//.code/index still holds stage 1/2/3 (unmerged) entries and otherwise builds the tree
	//from the stage-0 index (write-tree kernel), commits it with parents HEAD,MERGE_HEAD
	//(in that order) and the MERGE_MSG message (fallback: the P110 default message, then
	//"Merge <short oid>"), moves the current branch/HEAD atomically through
	//update_ref_atomic (reflog included) and only then removes MERGE_HEAD/MERGE_MSG/
	//MERGE_NAME. add replaces the stage 1/2/3 entries of the added paths with a stage 0
	//entry and keeps the other unmerged paths, so a multi-path conflict is resolved path
	//by path. status --porcelain reports unmerged paths as UU (both modified), AA (both
	//added), DU (deleted by us) or UD (deleted by them) and appends "conflicts=<n>" to the
	//summary only when n > 0, so the conflict-free summary stays byte-identical.
	//Not implemented: packfiles, index v2/stat cache, executable-bit modes (always
	//100644), zlib object storage, .git interoperability, index-side deletions written by a
	//CLI command (rm), branch delete/rename, tag delete, remote refs, packed-refs, fsck,
	//rename detection, diff3 base sections, MERGE_MODE/ORIG_HEAD, and MERGE_HEAD guards on
	//commit/checkout.
	class Ccode_vcs : public Object
	{
	public:
		std::string cwd;//process working directory, normalized
		std::string repo_root;//work tree that holds .code, empty when not found
		std::string repo_dir;//<repo_root>/.code
		Ccode_vcs_odb odb;//object store engine (object bytes/oid helpers)
		Ccode_vcs_refs refs;//refs/HEAD/revision layer (delegates object reads to odb)
		Ccode_vcs_index index;//read side of a git index / text L1 index (P112)
	public:
		Ccode_vcs();
		~Ccode_vcs();
		int my_init(void *p = nullptr);
		int run(std::vector<std::string> &args);//sub command dispatcher: 0 ok / 1 fail
		void sync_repo();//publish repo_dir/cwd to the odb/refs components
		size_t my_size() { return sizeof(Ccode_vcs); }
	public://sub commands
		int cmd_init(std::vector<std::string> &args);
		int cmd_hash_object(std::vector<std::string> &args);
		int cmd_cat_file(std::vector<std::string> &args);
		int cmd_rev_parse(std::vector<std::string> &args);
		int cmd_status(std::vector<std::string> &args);
		int cmd_write_tree(std::vector<std::string> &args);
		int cmd_add(std::vector<std::string> &args);
		int cmd_commit(std::vector<std::string> &args);
		int cmd_log(std::vector<std::string> &args);
		int cmd_diff(std::vector<std::string> &args);
		int cmd_rev_list(std::vector<std::string> &args);
		int cmd_branch(std::vector<std::string> &args);
		int cmd_tag(std::vector<std::string> &args);
		int cmd_checkout(std::vector<std::string> &args);
		int cmd_merge(std::vector<std::string> &args);
		int cmd_read_tree(std::vector<std::string> &args);
		int cmd_ls_files(std::vector<std::string> &args);
		int cmd_help();
	public://repository helpers
		bool find_repo();//search cwd and its parents for a .code directory
		bool find_index_repo();//search cwd and its parents for a .git or .code directory
	public://index, tree and work tree helpers
		int load_index(std::map<std::string, std::string> &index);
		int save_index(const std::map<std::string, std::string> &index);
		int rel_from_root(const std::string &path, std::string &rel);
		int add_file(const std::string &full, const std::string &rel,
			std::map<std::string, std::string> &changes);
		int add_path(const std::string &arg, std::map<std::string, std::string> &changes);
		int walk_add(const std::string &dir, const std::string &rel, int depth,
			std::map<std::string, std::string> &changes);
		int build_index_tree(code_vcs_tree_node &root, size_t &files);
		int write_tree_node(code_vcs_tree_node &node, size_t &trees, std::string &oid);
		int write_index_tree(std::string &oid, size_t &files);
	public://checkout helpers (P109)
		int checkout_dirty(const std::map<std::string, std::string> &target_files, bool &dirty);
		int write_worktree_file(const std::string &full, const std::vector<unsigned char> &payload);
	public://merge helpers (P110)
		int collect_ancestors(const std::string &commit_oid,
			std::map<std::string, char> &ancestors);//reachable commits, self included
		int find_merge_base(const std::string &ours,
			const std::map<std::string, char> &theirs_ancestors, std::string &base);//first-parent chain
		int merge_file_content(const std::string &base_oid, bool base_present,
			const std::string &ours_oid, bool ours_present,
			const std::string &theirs_oid, bool theirs_present,
			std::string &result_oid, bool &result_present, bool &conflict);
		int merge_files(const std::map<std::string, std::string> &base_files,
			const std::map<std::string, std::string> &ours_files,
			const std::map<std::string, std::string> &theirs_files,
			std::map<std::string, std::string> &result_files,
			std::vector<std::string> &conflicts);
		int build_files_tree(const std::map<std::string, std::string> &files,
			code_vcs_tree_node &root, size_t &count);//flat path -> blob => nested tree nodes
		int write_files_tree(const std::map<std::string, std::string> &files,
			std::string &oid, size_t &count);//write the tree objects of an arbitrary file map
		int materialize_files(const std::map<std::string, std::string> &old_files,
			const std::map<std::string, std::string> &target_files);//work tree + .code/index
	public://merge conflict state helpers (P113/P114)
		int merge_conflict_state(const std::map<std::string, std::string> &base_files,
			const std::map<std::string, std::string> &ours_files,
			const std::map<std::string, std::string> &theirs_files,
			const std::map<std::string, std::string> &clean_files,
			const std::vector<std::string> &conflicts,
			const std::string &target_oid, const std::string &target,
			const std::string &message);//markers + stages + MERGE_HEAD/MERGE_MSG/MERGE_NAME
		int merge_abort();//restore the HEAD tree into work tree/index, drop the merge state
		int merge_continue();//resolved index => tree + two-parent commit + ref/reflog + cleanup
		int merge_index_stages(std::map<std::string, unsigned int> &stages);//path -> 1<<stage
	public://commit helpers
		int read_ident(const std::string &author_arg, const std::string &date_arg,
			code_vcs_ident &ident);
	public://status helpers
		int walk_status(const std::string &dir, const std::string &rel, int depth,
			std::map<std::string, std::string> &index, std::map<std::string, std::string> &hits,
			int &untracked, int &modified);
		int status_porcelain();//three-way HEAD/index/work tree status as XY lines
	public://history and diff helpers
		int walk_worktree(const std::string &dir, const std::string &rel, int depth,
			std::map<std::string, std::string> &files);//rel path -> blob sha, "" when unreadable
	};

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
}

using namespace n_code_vcs;

#endif
