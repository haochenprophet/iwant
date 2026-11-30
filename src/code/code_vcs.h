#ifndef CODE_VCS_H
#define CODE_VCS_H

#include "object/object.h"
#include <map>
#include <string>
#include <vector>

namespace n_code_vcs {

	struct code_vcs_ident;
	struct code_vcs_commit;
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
	//Not implemented: packfiles, index v2/stat cache, executable-bit modes (always
	//100644), zlib object storage, .git interoperability, index-side deletions written by a
	//CLI command (rm), branch delete/rename, tag delete, remote refs, packed-refs, fsck,
	//rename detection and conflict stage 1/2/3 entries in the index.
	class Ccode_vcs : public Object
	{
	public:
		std::string cwd;//process working directory, normalized
		std::string repo_root;//work tree that holds .code, empty when not found
		std::string repo_dir;//<repo_root>/.code
	public:
		Ccode_vcs();
		~Ccode_vcs();
		int my_init(void *p = nullptr);
		int run(std::vector<std::string> &args);//sub command dispatcher: 0 ok / 1 fail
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
		int cmd_help();
	public://repository and ref helpers
		bool find_repo();//search cwd and its parents for a .code directory
		std::string object_path(const std::string &sha) const;
		int resolve_rev(const std::string &rev, std::string &sha);
		int resolve_commit(const std::string &rev, std::string &oid);//rev (empty => HEAD) that must name a commit
		int read_head(std::string &ref_name, std::string &sha);//0 symbolic (unborn => sha empty), 1 detached, -1 error
		int update_ref_atomic(const std::string &ref_name, const std::string &new_sha,
			const std::string &old_sha, const std::string &ident_line, const std::string &message);
		int append_reflog(const std::string &path, const std::string &old_sha,
			const std::string &new_sha, const std::string &ident_line, const std::string &message);
		bool ref_exists(const std::string &ref_name);
		int create_ref_locked(const std::string &ref_name, const std::string &sha);//refs/*: lock file + rename
		int write_head_atomic(const std::string &text);//HEAD through a lock file + rename
		int list_refs(const std::string &prefix, std::map<std::string, std::string> &refs);
		int walk_refs(const std::string &dir, const std::string &prefix,
			std::map<std::string, std::string> &refs, int depth);
		int peel_tag(const std::string &oid, std::string &peeled);//follow tag objects to the target object
	public://object helpers
		int read_file(const std::string &path, std::vector<unsigned char> &out, size_t max_size);
		int read_text(const std::string &path, std::string &text, size_t max_size);
		int build_object(const std::string &type, const std::vector<unsigned char> &payload,
			std::vector<unsigned char> &object);
		int build_blob(const std::vector<unsigned char> &payload, std::vector<unsigned char> &blob);
		int hash_blob(const std::vector<unsigned char> &blob, std::string &sha);
		int hash_file_blob(const std::string &path, std::string &sha);
		int write_object(const std::string &type, const std::vector<unsigned char> &payload,
			std::string &oid);
		int store_object(const std::string &sha, const std::vector<unsigned char> &blob);
		int read_object(const std::string &sha, std::vector<unsigned char> &blob);
		int read_object_any(const std::string &oid, std::string &type,
			std::vector<unsigned char> &payload);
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
		int resolve_checkout_target(const std::string &target, std::string &oid,
			std::string &branch, bool &detached);
		int checkout_dirty(const std::map<std::string, std::string> &target_files, bool &dirty);
		int write_worktree_file(const std::string &full, const std::vector<unsigned char> &payload);
	public://merge helpers (P110)
		int read_commit_files(const std::string &commit_oid,
			std::map<std::string, std::string> &files);//commit tree flattened to rel path -> blob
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
	public://commit helpers
		int read_ident(const std::string &author_arg, const std::string &date_arg,
			code_vcs_ident &ident);
		int build_commit_payload(const std::string &tree, const std::vector<std::string> &parents,
			const code_vcs_ident &ident, const std::string &message,
			std::vector<unsigned char> &payload);
		int parse_commit(const std::string &oid, const std::vector<unsigned char> &payload,
			code_vcs_commit &commit);
	public://status helpers
		int walk_status(const std::string &dir, const std::string &rel, int depth,
			std::map<std::string, std::string> &index, std::map<std::string, std::string> &hits,
			int &untracked, int &modified);
		int status_porcelain();//three-way HEAD/index/work tree status as XY lines
	public://history and diff helpers
		int head_tree_files(std::map<std::string, std::string> &files);//flatten HEAD commit tree, unborn => empty
		int flatten_tree(const std::string &tree_oid, const std::string &prefix,
			std::map<std::string, std::string> &files, int depth);
		int walk_worktree(const std::string &dir, const std::string &rel, int depth,
			std::map<std::string, std::string> &files);//rel path -> blob sha, "" when unreadable
		int read_blob_payload(const std::string &oid, std::vector<unsigned char> &payload);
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

	//commit identity/time; the same value is written to author and committer lines
	struct code_vcs_ident
	{
		std::string name;
		std::string email;
		long long date;//unix seconds
		std::string tz;//"+0800"
	};

	//parsed commit object payload (only the fields log/show need)
	struct code_vcs_commit
	{
		std::string oid;
		std::string tree;
		std::vector<std::string> parents;
		std::string author_name;
		std::string author_email;
		long long author_date;
		std::string subject;//first message line, no trailing CR/LF
	};
}

using namespace n_code_vcs;

#endif
