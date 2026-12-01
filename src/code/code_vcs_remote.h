#ifndef CODE_VCS_REMOTE_H
#define CODE_VCS_REMOTE_H

#include "object/object.h"
#include "code_vcs_odb.h"
#include "code_vcs_refs.h"
#include "code_vcs_tree.h"
#include "code_vcs_commit.h"
#include <map>
#include <string>
#include <vector>

#define CODE_VCS_REMOTE_CONFIG "config"//<repo>/.code/config, simple key=value lines
#define CODE_VCS_REMOTE_HEAD_DEFAULT "ref: refs/heads/master\n"//same default as init
#define CODE_VCS_REMOTE_MAX_NAME 64//remote name bytes: [A-Za-z0-9._-]
#define CODE_VCS_REMOTE_MAX_OBJECTS 100000//objects moved by one fetch/push (memory guard)
#define CODE_VCS_REMOTE_REF_PREFIX "refs/remotes/"//fetch writes refs/remotes/<name>/<branch>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the sub command entry points

	//remote name rules: 1..64 bytes of [A-Za-z0-9._-], no '/', no "..", not "."/".."/"HEAD".
	//A remote name becomes one path component of refs/remotes/<name>/<branch>, so the
	//generic ref name validation has to accept it later as well.
	bool code_vcs_is_valid_remote_name(const std::string &name);

	//<repo>/.code/config: text lines "key=value", unknown lines are preserved. A remote is
	//recorded as "remote.<name>.url=<abs path>"; value editing is done by an atomic
	//<config>.lock + rename (code_vcs_write_file_locked), so a crash never truncates it.
	int code_vcs_config_read(const std::string &path, std::vector<std::string> &lines);
	int code_vcs_config_get(const std::vector<std::string> &lines, const std::string &key,
		std::string &value);
	int code_vcs_config_set(const std::string &path, const std::string &key, const std::string &value);
	int code_vcs_config_remove(const std::string &path, const std::string &key);
	int code_vcs_config_list_remotes(const std::string &path, std::map<std::string, std::string> &remotes);

	//resolve a local repository path to its .code directory (P118 local protocol):
	//  "<root>/.code"           a bare repo created by "init --bare" or a normal work tree repo;
	//  "<root>" itself          the .code directory passed directly.
	//return 0 found, 1 path missing (push may create a bare repository there), 2 present but
	//not a usable .code repository (no object store, regular file, non-empty non-repo dir).
	int code_vcs_remote_locate(const std::string &path, std::string &code_dir);

	//create <root>/.code as a bare repository skeleton (objects/refs/heads/HEAD/index);
	//shared by "init --bare" and the auto-init of "push" to a missing remote path
	int code_vcs_init_bare_repo(const std::string &root, std::string &err);

	//Ccode_vcs_remote: local path protocol of the vcs engine (P118). A remote is a local
	//repository path configured in <repo>/.code/config; it is a bare .code root (init --bare),
	//a normal work tree root, or a .code directory itself. Only the native object format is
	//transported: raw files under .code/objects/<2 hex>/<62 hex> are copied and their content
	//address is re-verified, so every pushed/fetched object keeps its oid byte for byte.
	//  - remote [add|remove]; list prints "vcs_remote_line <name> <path>" + "vcs_remote=ok remotes=N";
	//  - fetch <remote> [--tags] [--prune]: copies the remote object store into the local one
	//    (P132: the loose objects plus the records of the remote objects.pack are decoded and
	//    stored as loose objects, so a packed-only remote needs no "unpack"), then updates
	//    refs/remotes/<name>/<branch> for every remote refs/heads/* (the heads and
	//    tags are enumerated through the P130 loose+packed merge); --tags also
	//    writes the remote refs/tags/* into the local refs/tags/* (an equal tag is skipped, a
	//    different local value is a conflict: the command fails before writing any ref) and
	//    --prune deletes the local refs/remotes/<name>/* refs whose branch the remote no
	//    longer has through Ccode_vcs_refs::delete_ref (P131 loose + packed-refs delete);
	//    with --tags it also deletes the local refs/tags/* refs the remote no longer has.
	//    Every deleted ref prints "vcs_fetch_prune_line <full ref name>"; the summary line
	//    keeps "tags=T pruned=P" (pruned counts stale tracking refs and pruned tags);
	//  - push <remote> <branch>: copies the commit/tree/blob objects reachable from the local
	//    branch (objects already present in the remote are skipped; P132: an object that only
	//    the remote objects.pack holds still gets a loose copy because the transport never
	//    rewrites the remote pack), refuses a non-fast-forward
	//    (remote branch oid not an ancestor of the pushed commit) and atomically updates the
	//    remote refs/heads/<branch>, pointing the remote HEAD at the first branch;
	//  - push <remote> --all | --tags: one pass over every local refs/heads/* branch or every
	//    refs/tags/* ref. An annotated tag pushes its tag object and follows the target object
	//    chain. Every accepted ref prints "vcs_push_ref=ok branch=<b|tag t> from=... to=..." and
	//    the run ends with "vcs_push=ok remote=<name> refs=N objects=M"; a non-fast-forward
	//    branch (or an existing remote tag with a different object) is refused per ref, the other
	//    refs are still pushed and the command exits 1 with "vcs_push=fail ... failed=F";
	//  - clone <path> <dir>: creates the target repository skeleton, copies objects and
	//    refs/heads, copies HEAD (fallback: master or the only branch) and materializes the
	//    HEAD tree into the new work tree (.code/index rewritten).
	//P130: every remote ref read uses the shared repository-path readers
	//(code_vcs_read_repo_ref/code_vcs_list_repo_refs of code_vcs_refs.h): the loose ref file
	//first, then <remote>/.code/packed-refs. So a remote folded by "pack-refs --prune" is
	//still read correctly: fetch/push --all enumerate its packed heads/tags, push compares
	//against the packed old value (a packed-only branch can no longer look like "none" and
	//bypass the non-fast-forward/tag conflict guard) and a remote HEAD pointing at a packed
	//branch is born, so push does not re-point it. Before P130 those reads were loose-only.
	//P132: the object transport also reads the remote pack: fetch/clone enumerate the
	//<remote>/.code/objects.pack.idx entries (VSPK v1/v2/v3, decoded through the P121/P123/
	//P124 readers) and materialize them locally as loose objects, so a remote folded by
	//"gc --pack" is fetchable/clonable without "unpack"; a missing/incomplete pair or a
	//malformed container is a "vcs_error: ..." failure (exit 1). Push writes loose and never
	//touches the remote pack, so a packed remote keeps working for both directions.
	//P133: "push <remote> <branch> --force-with-lease" adds the git force-with-lease guard.
	//The remote old value stays the P130 loose+packed read and the expected value is the local
	//tracking ref refs/remotes/<remote>/<branch> (read through the same merge reader; a missing
	//tracking ref means the lease expects "none"). An exact match allows the forced update: the
	//non-fast-forward guard is skipped, the remote branch is moved through the same
	//lock+rename and the frozen "vcs_push=ok remote=<name> branch=<b> from=<old> to=<new>
	//objects=<n>" line keeps reporting the replaced remote value. A mismatch prints
	//"vcs_error: failed to push some refs (stale info)" and exits 1 without writing any object
	//or ref. --all/--tags accept no option, so their combination with --force-with-lease is a
	//usage error; without the option the single branch push stays fast-forward only. The check
	//is a read-compare-write (the remote ref lock only serializes the rename), not a CAS.
	//missing behavior: no network transport/auth, no packfile transport (fetch/clone decode
	//packed objects into loose files instead of copying the container; push never appends to
	//the remote pack), no refspec config/wildcards, no plain --force, no lease variant with an
	//explicit expected oid and no remote ref deletion on the push side (push --delete);
	//fetch --tags --prune only deletes the local tags and there is no cross-process
	//compare-and-swap (the ref lock file serializes the rename but the old oid is not
	//re-checked after it was read).
	class Ccode_vcs_remote : public Object
	{
	public:
		std::string cwd;//process working directory, published by Ccode_vcs
		std::string repo_root;//work tree that holds .code, published by Ccode_vcs
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
		Ccode_vcs_odb *odb;//object store owned by Ccode_vcs
		Ccode_vcs_refs *refs;//refs/HEAD layer owned by Ccode_vcs
		Ccode_vcs_tree *tree;//tree/index/work tree layer owned by Ccode_vcs
		Ccode_vcs_commit *commit;//commit identity/chain layer owned by Ccode_vcs
	public:
		Ccode_vcs_remote();
		~Ccode_vcs_remote();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_remote); }
	public://sub commands (wrapped by Ccode_vcs::cmd_remote/cmd_fetch/cmd_push/cmd_clone)
		int cmd_remote(std::vector<std::string> &args, Ccode_vcs &vcs);
		int cmd_fetch(std::vector<std::string> &args, Ccode_vcs &vcs);
		int cmd_push(std::vector<std::string> &args, Ccode_vcs &vcs);
		int cmd_clone(std::vector<std::string> &args, Ccode_vcs &vcs);
	public://helpers
		std::string config_path() const;
		int find_remote(const std::string &name, std::string &url);
	};
}

using namespace n_code_vcs;

#endif
