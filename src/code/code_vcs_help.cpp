#include "code_vcs_help.h"

#include <stddef.h>

namespace n_code_vcs {

	//P142: the frozen `vcs help` text, one row per line (the former Ccode_vcs::cmd_help
	//printf arguments moved verbatim). The rows keep the original indentation, spacing
	//and wording; no row carries a trailing newline, Ccode_vcs::cmd_help appends it.
	const char *const code_vcs_help_lines[] = {
		"usage:code_vcs <subcommand> [args]",
		"subcommands:",
		"  init [dir]              create the .code repository skeleton",
		"  init --bare [dir]       create the .code skeleton without a work tree (remote side)",
		"  hash-object [-w] <file> hash a blob, -w stores it in .code/objects",
		"  cat-file -t <sha>       print object type",
		"  cat-file -p <sha>       print object payload to stdout (meta goes to stderr)",
		"  rev-parse <rev>         resolve HEAD | refs/heads/<name> | <name>",
		"  status [--short]        compare work tree files with .code/index",
		"  status --porcelain      three-way HEAD/index/work tree status as XY lines",
		"                          conflict codes: UU both modified, AA both added, DU deleted by us, UD deleted by them",
		"  diff [--cached]         simplified line diff: work tree vs index, or index vs HEAD",
		"  rev-list [--max-count N] walk first-parent commit history from HEAD",
		"  add <path>...           hash blobs and stage them in .code/index",
		"  write-tree              build and write tree objects from the index",
		"  commit -m <msg> [-a]    write-tree + commit object + update refs/heads/master",
		"                          refused while .code/MERGE_HEAD exists (use merge --continue or --abort)",
		"                          refused while a cherry-pick or rebase is in progress (continue/abort it first)",
		"  log                     walk the commit history from HEAD",
		"  branch [<name> [<rev>]] list branches, or create refs/heads/<name> at <rev> (default HEAD)",
		"  branch -d|-D <name>     delete a branch: -d refuses unmerged and both refuse the checked out branch",
		"  tag [<name> [<rev>]] [-m <msg>]  list tags, or create a lightweight/annotated tag",
		"  tag -d <name>           delete a lightweight or annotated tag (loose + packed-refs)",
		"  checkout <branch|commit> switch branch or detach HEAD, overwrite the work tree",
		"                          refused while a merge, cherry-pick or rebase is in progress",
		"  merge <branch|oid> [--ff-only] [--no-ff] [-m <msg>] [--no-markers]  fast-forward or three-way merge",
		"  merge --abort           restore the HEAD tree into work tree/index and drop the merge state",
		"  merge --continue        commit a resolved merge: stage-0 index, parents HEAD+MERGE_HEAD, reflog",
		"                          conflict marker style: VCS_MERGE_CONFLICT_STYLE=diff3 adds a \"||||||| base\" section",
		"  cherry-pick <commit> [--no-commit]  three-way pick of one commit onto HEAD",
		"                          base = first parent of <commit>, ours = HEAD tree, theirs = <commit> tree",
		"                          clean: new commit (source author, local committer, parent HEAD) + ref/reflog",
		"                          --no-commit: stage the merged result only, no commit and no ref move",
		"  cherry-pick --continue  commit the resolved stage-0 index (author/message from CHERRY_PICK_HEAD)",
		"  cherry-pick --abort     restore the HEAD tree into work tree/index and drop CHERRY_PICK_* state",
		"                          a conflict writes markers, index stages 1/2/3 and CHERRY_PICK_HEAD/CHERRY_PICK_MSG",
		"  rebase <upstream>       up-to-date | fast-forward | replay first-parent commits onto <upstream>",
		"                          each replayed commit keeps its author; the current ref moves per pick (reflog)",
		"  rebase --continue       commit the resolved index, then replay the remaining REBASE_TODO commits",
		"  rebase --abort          restore ORIG_HEAD into work tree/index and drop the rebase state",
		"                          a conflict writes markers, index stages 1/2/3 and REBASE_HEAD/REBASE_UPSTREAM/",
		"                          REBASE_TODO/ORIG_HEAD state (VCS_MERGE_CONFLICT_STYLE selects the markers)",
		"  read-tree [--index <path>]  read a git index (v2/v3) or the text .code/index, print the entry count",
		"  ls-files [--stage]      list index entries as mode oid [stage] path",
		"  remote                  list remotes: vcs_remote_line <name> <path>, then vcs_remote=ok remotes=N",
		"  remote add <name> <path|file://url>    record remote.<name>.url=<path> in .code/config (atomic write)",
		"  remote remove <name>    drop a configured remote",
		"  fetch <remote> [--tags] [--prune]  copy a local .code remote and update refs/remotes/<name>/<branch>",
		"                          --tags also syncs refs/tags/* (a conflicting local tag fails the command)",
		"                          remote objects.pack objects are decoded to loose ones (no unpack needed)",
		"                          --prune deletes the stale tracking refs (loose + packed-refs) the remote lost",
		"                          --tags --prune also deletes the local tags the remote no longer has",
		"  push <remote> <branch>  copy reachable objects, fast-forward only, update the remote branch+HEAD",
		"                          a missing remote path is initialized with init --bare first",
		"                          after the ref update a remote that already has objects.pack folds every",
		"                          loose object into it and prints packed=P (a remote without a pack stays loose)",
		"  push <remote> <branch> --force-with-lease  force update only when the remote old value",
		"                          equals refs/remotes/<remote>/<branch> (no tracking ref = none);",
		"                          otherwise \"vcs_error: failed to push some refs (stale info)\" exit 1",
		"  push <remote> --all     push every local branch; a non-fast-forward ref is refused and the run fails",
		"  push <remote> --tags    push every refs/tags/* ref (lightweight and annotated tags)",
		"  clone <path|url> <dir>  clone a local .code repository or a static http(s)/ftp bundle",
		"  reflog [show] [--limit N]  print reflog lines vcs_reflog_line <old> <new> <ident> <msg>",
		"  reset [--soft|--mixed|--hard] [<rev>]  move the current ref to <rev> (default --mixed HEAD)",
		"                          --soft: ref only; --mixed: ref+index; --hard: ref+index+work tree (overwrites local changes)",
		"  gc [--dry-run]          prune loose objects unreachable from refs/HEAD/reflogs; --dry-run only reports",
		"  gc --pack [--dry-run]   prune unreachable loose objects, then rebuild .code/objects.pack with the",
		"                          reachable objects only (v3 deflate records) and remove the packed loose copies",
		"  pack [--prune]          write every loose object into .code/objects.pack + objects.pack.idx (v3)",
		"                          --prune deletes the packed loose files and the empty fan directories",
		"  unpack [--prune]        restore every packed object as a loose object; --prune deletes pack+index",
		"  verify [--pack]         verify loose object ids (default) or the pack header/index/records/inflate/adler32/trailer",
		"  repack [--dry-run]      rebuild .code/objects.pack with only the reachable objects (v3) and remove",
		"                          the unreachable pack records and the packed loose copies; --dry-run only reports",
		"  pack-refs [--prune]     write .code/packed-refs from refs/heads + refs/tags; --prune drops the packed loose refs",
		"  import-git <git-dir> [--dry-run]  read-only translate a git pack (sha1) into .code sha256 objects",
		"  export-git <dir> [--ref <ref>] [--packed-refs] [--worktree] [--no-stat]",
		"  export-bundle <dir>      export MANIFEST + clone-visible files for http(s)/ftp serving",
		"                          write a standard git repository (sha1) from the .code objects: loose",
		"                          objects, loose or packed refs, HEAD/config and a DIRC v2 .git/index;",
		"                          --worktree also materializes the HEAD commit tree into <dir> and records",
		"                          the real index stat; --no-stat keeps the all zero (legacy) stat cache",
		"  submodule               list .gitmodules entries: vcs_submodule_line <name> <path> <url>",
		"  help                    print this help",
	};

	const size_t code_vcs_help_count = sizeof(code_vcs_help_lines) / sizeof(code_vcs_help_lines[0]);
}

#ifndef CODE_VCS_HELP_TEST
#define CODE_VCS_HELP_TEST 0//1
#endif

#if CODE_VCS_HELP_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
