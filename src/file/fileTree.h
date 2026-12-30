#ifndef FILETREE_H
#define FILETREE_H

#include "object/object.h"
#include "tree/tree.h"

#include <cstddef>
#include <string>
#include <vector>

namespace n_fileTree {

	//Kind of a filesystem entry, stored in tree_node::type.
	enum class FileTreeKind
	{
		unknown = 0,
		regular = 1,
		directory = 2,
		symlink = 3,
		fifo = 4,
		socket = 5,
		block_device = 6,
		char_device = 7,
		other = 8
	};

	//Node metadata flags.
	enum
	{
		file_tree_flag_hidden = 1u << 0,
		file_tree_flag_readonly = 1u << 1,
		file_tree_flag_executable = 1u << 2,
		file_tree_flag_symlink = 1u << 3,
		file_tree_flag_reparse = 1u << 4,//Windows reparse point (symlink/junction)
		file_tree_flag_followed = 1u << 5,//symlink target metadata/children were followed
		file_tree_flag_error = 1u << 6,//metadata or directory read failed; see errors()
		file_tree_flag_cycle = 1u << 7//directory identity already visited; children not expanded
	};

	enum class FileTreeSort
	{
		name = 0,//bytewise ascending (deterministic default)
		size = 1,//size descending, name ascending on ties
		mtime = 2,//mtime descending, name ascending on ties
		none = 3//filesystem enumeration order (not portable/deterministic)
	};

	//Hard safety limits. max_depth==(size_t)-1 means "no user limit, up to the
	//hard cap"; max_depth==0 lists the root only. max_entries is validated
	//against FILE_TREE_MAX_ENTRIES (1..2,000,000).
	enum
	{
		FILE_TREE_DEFAULT_MAX_ENTRIES = 1000000,
		FILE_TREE_MAX_ENTRIES = 2000000,
		FILE_TREE_HARD_DEPTH_MAX = 4096
	};
	static const size_t FILE_TREE_DEFAULT_MAX_DEPTH = (size_t)-1;

	struct FileTreeOptions
	{
		size_t max_depth;//(size_t)-1: unlimited (hard cap 4096); 0: root only
		size_t max_entries;//1..FILE_TREE_MAX_ENTRIES
		bool follow_symlinks;//false: lstat, list links without descending
		bool include_hidden;//true: dot names / Windows hidden entries
		bool collect_errors;//true: record per-entry failures in errors()
		FileTreeSort sort;//child ordering

		FileTreeOptions();
	};

	//Filesystem attributes captured for one entry. Stored in tree_node::payload as
	//an owned custom tree_payload (tag "filetree.meta.v1"); Ctree deep copies clone
	//it through ops.clone. mode is the permission/special bits (07777) on POSIX
	//and 0 on Windows (use windows_attributes/flags there). times are Unix epoch
	//seconds + nanoseconds in [0, 999999999]. symlink_target is the readlink()
	//target on POSIX and a best-effort resolved target on Windows (empty when it
	//cannot be read). Size is the logical file size from stat/lstat; total_bytes
	//in FileTreeStats sums regular files only.
	struct FileTreeMeta
	{
		FileTreeKind kind;
		unsigned int mode;
		unsigned int flags;
		unsigned int windows_attributes;
		unsigned long long size;
		unsigned long long blocks;
		long long mtime_sec;
		long long mtime_nsec;
		long long atime_sec;
		long long atime_nsec;
		long long ctime_sec;
		long long ctime_nsec;
		unsigned long long dev;
		unsigned long long ino;
		unsigned long long nlink;
		unsigned long long uid;
		unsigned long long gid;
		std::string symlink_target;

		FileTreeMeta();
		void clear();
	};

	struct FileTreeError
	{
		std::string path;
		std::string operation;//"stat", "open-dir", "read-dir", "readlink", "limit", "depth", "alloc"
		int code;//errno or Win32 error code, 0 for synthetic limits
		std::string text() const;
	};

	struct FileTreeStats
	{
		size_t entries;//all nodes including root
		size_t files;
		size_t directories;
		size_t symlinks;
		size_t others;
		unsigned long long total_bytes;//sum of regular file sizes; saturates on overflow
		unsigned long long total_blocks;
		size_t max_depth;//deepest node depth (root is 0)
		size_t errors;
		bool truncated;//max_entries/max_depth hard cap stopped expansion
		bool bytes_saturated;//total_bytes/total_blocks hit ULLONG_MAX

		FileTreeStats();
		void clear();
	};

	//Query filter applied to a built tree by find(). Empty pattern matches any
	//name; wildcard syntax is '*' and '?' (the same subset as file glob).
	struct FileTreeQuery
	{
		std::string pattern;
		bool filter_kind;
		FileTreeKind kind;
		bool has_min_size;
		unsigned long long min_size;
		bool has_max_size;
		unsigned long long max_size;
		size_t max_depth;//0 = no query depth limit (root=0, children=1, ...)
		bool include_root;
		bool case_insensitive;

		FileTreeQuery();
	};

	//Result of comparing two built snapshots in diff().
	enum class FileTreeChangeKind
	{
		added = 1,
		removed = 2,
		changed = 3
	};

	struct FileTreeChange
	{
		FileTreeChangeKind kind;
		std::string path;//relative path, "." for the root
		std::string detail;//optional human-readable reason for changed

		FileTreeChange();
	};

	//Filesystem tree built and owned by the tree package (Ctree/tree_node).
	//
	//Ownership and invariants:
	//  - Exactly one owned root node (Ctree::new_root); all descendants are owned
	//    tree_nodes allocated by new_child. Destruction clears the Ctree.
	//  - Each node stores its name in tree_node::label, kind in type, mode in
	//    property, logical file size in value (0 for non-regular entries; actual
	//    attributes live in the FileTreeMeta payload), and parent links maintained
	//    by tree_node::add_sub_node.
	//  - Children are ordered by options().sort; name sort is deterministic.
	//  - build() is iterative (deep trees never recurse on the call stack), never
	//    follows symlinks/reparse points unless follow_symlinks is set, records
	//    per-entry errors instead of aborting, and bounds work with max_depth and
	//    max_entries. Cycles in followed directory graphs are cut by a visited
	//    (dev,ino)/(volume,file-id) set and marked file_tree_flag_cycle.
	//  - node_at()/relative paths are lexically confined to the root: ".." and
	//    absolute paths outside the root are rejected. Operations additionally
	//    require the root and every intermediate component to be a real directory
	//    (not a symlink) and re-check the tree before acting; like every
	//    path-based file API there remains an OS-level TOCTOU window.
	//  - Errors returned by operations are reported with Error: style messages by
	//    the CLI and via err_out in the programmatic API; a failed operation never
	//    leaves the in-memory tree silently inconsistent (refresh is attempted).
	class CfileTree :public Object
	{
	public:
		n_tree::Ctree tree_;//owned tree package forest (one root)
	private:
		std::string root_path_;//trimmed root as passed to build()
		FileTreeOptions options_;
		std::vector<FileTreeError> errors_;
		FileTreeStats stats_;
		bool built_;
		bool truncated_;
	public:
		CfileTree();
		CfileTree(const CfileTree &other);
		CfileTree &operator = (const CfileTree &other);
		~CfileTree();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(CfileTree); }

		// ---- build / lifecycle ----
		//Build a tree rooted at path. Returns 0 when the root was stat'ed and the
		//tree is available (per-entry errors are collected in errors()), and -1 on
		//invalid options/root access/allocation failure (tree is left empty).
		int build(const std::string &path, const FileTreeOptions &options = FileTreeOptions());
		int build(const char *path, const FileTreeOptions &options = FileTreeOptions());
		int rebuild();//build root_path_ with options_ again
		void clear();
		bool built() const { return this->built_; }
		bool empty() const { return this->tree_.empty(); }
		const std::string &root_path() const { return this->root_path_; }
		const FileTreeOptions &options() const { return this->options_; }
		const std::vector<FileTreeError> &errors() const { return this->errors_; }
		const FileTreeStats &stats() const { return this->stats_; }
		bool truncated() const { return this->stats_.truncated; }
		void refresh_stats();//recompute cached stats after external tree_/metadata edits

		// ---- tree package access / traversal ----
		n_tree::Ctree &tree() { return this->tree_; }
		const n_tree::Ctree &tree() const { return this->tree_; }
		tree_node *root() const;
		size_t size() const { return this->tree_.size(); }
		int height() const { return this->tree_.height(); }
		std::vector<tree_node *> preorder() const { return this->tree_.preorder(); }
		std::vector<tree_node *> postorder() const { return this->tree_.postorder(); }
		std::vector<tree_node *> level_order() const { return this->tree_.level_order(); }

		// ---- metadata and paths ----
		static const FileTreeMeta *meta_of(const tree_node *node);
		const FileTreeMeta *meta(const tree_node *node) const { return CfileTree::meta_of(node); }
		static bool kind_is_dir(const tree_node *node);
		static bool kind_is_file(const tree_node *node);
		std::string name_of(const tree_node *node) const;
		//Path as root_path()/component/...; root itself returns root_path().
		std::string path_of(const tree_node *node) const;
		//Path relative to the root: "." for the root, "a/b" otherwise (platform
		//separator; on Windows both separators are accepted by node_at()).
		std::string relative_path_of(const tree_node *node) const;
		size_t depth_of(const tree_node *node) const;
		//Resolve a path relative to the root, or an absolute path strictly inside
		//the root. Returns nullptr when invalid/outside/not present.
		tree_node *node_at(const std::string &path) const;

		// ---- queries / algorithms ----
		std::vector<tree_node *> find(const FileTreeQuery &query) const;
		tree_node *lca_nodes(tree_node *a, tree_node *b) const;
		int distance_nodes(const tree_node *a, const tree_node *b) const;
		tree_node *lca_paths(const std::string &path_a, const std::string &path_b) const;
		int distance_paths(const std::string &path_a, const std::string &path_b) const;
		//Deterministic ordered snapshot hash over names + snapshot metadata
		//(kind, flags, size, mode, mtime, windows_attributes, symlink target).
		//Returns false on an empty/malformed tree.
		bool snapshot_hash(unsigned long long &out) const;
		bool same_snapshot(const CfileTree &other) const;
		//Compare this snapshot (a) with other (b); writes added/removed/changed
		//entries in preorder of a then b. Returns false only for invalid trees.
		bool diff(const CfileTree &other, std::vector<FileTreeChange> &out) const;
		//Internal invariants; with live=true also rebuilds into a temporary tree
		//and reports filesystem drift (missing/added/changed entries) as issues.
		bool check(bool live, std::vector<std::string> &issues) const;

		// ---- safe management operations ----
		//Relative paths are lexically confined to the built root; intermediate
		//entries must be real directories (not symlinks), '..' is rejected, and
		//the operation refreshes the tree before returning. err_out receives a
		//short diagnostic. remove with recursive=false only removes files, links
		//and empty directories; recursive removal never follows symlinks and
		//refuses the root itself. rename moves within the same parent unless
		//new_path is relative to the root (both forms are confined).
		int make_directory(const std::string &rel_path, bool parents, std::string *err_out = nullptr);
		int touch_file(const std::string &rel_path, std::string *err_out = nullptr);
		int remove_path(const std::string &rel_path, bool recursive, std::string *err_out = nullptr);
		int rename_path(const std::string &rel_path, const std::string &new_path, std::string *err_out = nullptr);
		int chmod_path(const std::string &rel_path, unsigned int mode, std::string *err_out = nullptr);
		int set_times_path(const std::string &rel_path, long long mtime, std::string *err_out = nullptr);

		// ---- CLI helpers ----
		static bool glob_match(const char *name, const char *pattern, bool case_insensitive = false);
		//Tree rendering used by `file tree`: root line + 2-space indentation,
		//directories marked '/', symlinks/reparse points '@', followed links keep
		//the '@' marker; attrs appends a deterministic [kind size=... mode=...]
		//bracket. Returns the complete text including the final newline.
		std::string render_tree(bool attrs) const;
		std::string to_json() const;
		std::string render_stats(bool json) const;
		static int run_tree_cli(int argc, char *argv[], bool silent, int &ret);
		static int run_ftree_cli(int argc, char *argv[], bool silent, int &ret);
	};
}

using namespace n_fileTree;

#endif
