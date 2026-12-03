#ifndef CODE_VCS_H
#define CODE_VCS_H

#include "object/object.h"
#include "code_vcs_repo.h"
#include "code_vcs_odb.h"
#include "code_vcs_refs.h"
#include "code_vcs_index.h"
#include "code_vcs_tree.h"
#include "code_vcs_commit.h"
#include "code_vcs_rev.h"
#include "code_vcs_object.h"
#include "code_vcs_branch.h"
#include "code_vcs_history.h"
#include "code_vcs_work.h"
#include "code_vcs_merge.h"
#include "code_vcs_remote.h"
#include "code_vcs_gc.h"
#include "code_vcs_status.h"
#include "code_vcs_diff.h"
#include "code_vcs_pack.h"
#include "code_vcs_gitpack.h"
#include "code_vcs_transport.h"
#include "code_vcs_submodule.h"
#include <map>
#include <string>
#include <vector>

namespace n_code_vcs {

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
	//class keeps the command layer (cmd_*, run/help, merge engine); P115 moves its index
	//load/save, tree write, work tree materialization and checkout into Ccode_vcs_tree.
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
	//P115: the tree layer (Ccode_vcs_tree: path guards, text index load/save, tree object
	//build/write, work tree walk/materialize, checkout) and the commit layer
	//(Ccode_vcs_commit: identity, payload build/parse delegation, parent chain,
	//commit/log/rev-list) are split out of this class, which keeps the command dispatch.
	//"commit" is refused while .code/MERGE_HEAD exists (finish with merge --continue or
	//cancel with merge --abort) and "checkout" is refused while a merge is in progress
	//(abort it first); merge --abort/--continue keep working.
	//P116: the merge engine (three-way line merge, LCS, xdl_merge marker engine, merge
	//state MERGE_HEAD/MERGE_MSG/MERGE_NAME, merge_conflict_state, merge_abort,
	//merge_continue and cmd_merge) moved into Ccode_vcs_merge, which this class owns as
	//the "merge" component and delegates to; the conflict marker layout also gains the
	//git diff3 style ("||||||| base" section) selected by VCS_MERGE_CONFLICT_STYLE=diff3,
	//while the default stays the P113 two way markers byte for byte.
	//P117: cherry-pick <commit> [--no-commit] and rebase <upstream> are built on the same
	//merge engine inside Ccode_vcs_merge (cmd_cherry_pick/cmd_rebase); cherry-pick merges
	//base=first parent of the picked commit, ours=HEAD tree, theirs=picked tree, commits
	//the merged tree with the original author and the local committer, and a conflict
	//leaves CHERRY_PICK_HEAD/CHERRY_PICK_MSG plus the P113 stage/marker state so
	//--continue/--abort work; rebase walks the first-parent picks after the merge base
	//oldest first (REBASE_HEAD/REBASE_UPSTREAM/REBASE_TODO/ORIG_HEAD state), moving the
	//current branch after every pick. commit and checkout are refused while a
	//cherry-pick or rebase is in progress, exactly like the MERGE_HEAD guard.
	//P118: the local path remote protocol lives in Ccode_vcs_remote (remote/fetch/push/clone);
	//a remote is a local .code repository path recorded as remote.<name>.url in
	//<repo>/.code/config, "init --bare" creates the bare .code skeleton a remote needs, fetch
	//copies the remote object store and writes refs/remotes/<name>/<branch>, push copies the
	//commit/tree/blob objects reachable from one local branch (fast-forward only) and clone
	//creates a new work tree from a local repository. Objects are transported as the raw
	//native object files and their content address is re-verified, so oids never change.
	//P119: reflog read side + reset + gc. "reflog [show] [--limit N]" prints the reflog lines
	//of .code/logs/HEAD (falling back to / supplemented by the current branch reflog in
	//.code/logs/refs/heads/<b>) as "vcs_reflog_line <old> <new> <ident> <msg>"; --limit keeps
	//the newest N entries and "entries" counts the printed lines. "reset [--soft|--mixed|
	//--hard] [<rev>]" moves the current branch ref (or a detached HEAD) to <rev> (default
	//HEAD) through the atomic ref update + reflog line "reset: moving to <rev>"; --soft only
	//moves the ref, --mixed also rewrites .code/index from the target tree (stage 0, L1 text
	//index), --hard also materializes the target tree into the work tree, overwriting
	//uncommitted changes and deleting the old tracked files that left the tree (untracked
	//files stay, exactly like git reset --hard). reset is refused while MERGE_HEAD,
	//CHERRY_PICK_HEAD or REBASE_HEAD exists. "gc [--dry-run]" walks refs/heads, refs/tags,
	//refs/remotes, HEAD and every old/new reflog object name, then deletes the loose objects
	//under .code/objects that the walk did not reach (Ccode_vcs_gc worker); git packfiles and
	//the age/grace period of git prune are not modelled, and the index is not a gc root.
	//P120: the status computation and the merge-stage conflict bookkeeping moved into
	//Ccode_vcs_status (the status [--short] work tree walk, the status --porcelain
	//three-way XY lines with the UU/AA/DU/UD conflict codes, merge_index_stages and the
	//conflict index write of add), and the line diff writer into Ccode_vcs_diff (cmd_diff
	//and the simplified unified block generator). This class keeps cmd_status/cmd_diff as
	//thin delegates, and merge_index_stages stays a one line delegate because the
	//Ccode_vcs_merge conflict guards keep calling it.
	//P121: the self-developed pack container (Ccode_vcs_pack) adds "pack [--prune]",
	//"unpack [--prune]" and "verify [--pack]". <repo>/.code/objects.pack holds a "VSPK"
	//header, 41 byte records (type byte, raw SHA-256 oid, u64 payload length, verbatim
	//payload) and a 32 byte SHA-256 trailer; objects.pack.idx holds "VSPI", version/count and
	//oid sorted 40 byte entries (raw oid + u64 record offset). The format is not a git pack
	//(no zlib/delta, no pack-<sha> multi pack, SHA-256 and a different byte layout); the
	//loose object store stays primary and Ccode_vcs_odb::read_object/has_object fall back to
	//the pack when the loose file is missing, so cat-file/checkout/log/gc keep working after
	//a "pack --prune".
	//P122: the remote protocol grows refspec-like options and the gc learns to repack.
	//"fetch <remote> [--tags] [--prune]" syncs remote refs/tags/* into the local tags (an
	//equal tag is skipped, a conflicting value fails before writing any ref) and deletes the
	//local refs/remotes/<name>/* tracking refs (with their reflogs) whose branch left the
	//remote; its line appends "tags=T pruned=P" after the frozen P118 prefix.
	//"push <remote> --all|--tags" pushes every local refs/heads/* branch or every
	//refs/tags/* ref in one pass, follows an annotated tag object to its target during the
	//object walk, prints one "vcs_push_ref=ok branch=<b|tag t> from=... to=..." per accepted
	//ref plus "vcs_push=ok remote=<name> refs=N objects=M", refuses a non-fast-forward branch
	//or an existing different tag per ref and fails the run after the other refs are pushed.
	//"gc --pack" prunes the unreachable loose objects and then delegates the remaining loose
	//objects to the pack worker (cmd_pack --prune): the cumulative objects.pack/idx is
	//rewritten, the packed loose files and empty fan directories are deleted, and the packed
	//objects stay readable through the loose-first/pack-fallback read path; --dry-run reports
	//the would-be counters without writing. Plain gc/--dry-run and the single branch
	//fetch/push output lines stay byte-identical.
	//P123: "repack" rebuilds the pack. "repack [--dry-run]" computes the reachable object set
	//of every ref/HEAD/reflog (Ccode_vcs_gc::collect_reachable, the same walk as gc) and
	//rebuilds objects.pack + objects.pack.idx with only those objects: the unreachable records
	//of the old pack disappear, the reachable loose objects are packed and their loose copies
	//are removed, and unreachable loose files stay for gc. It prints
	//"vcs_repack=ok objects=N dropped=M bytes=B" (dry-run: "... dropped=M dry_run=1") and fails
	//without touching the old files when the old pack is corrupt or when there is no pack and
	//no loose object.
	//P124: the pack container is version 3 and every record payload is one real zlib stream
	//(RFC1950 wrapper around an RFC1951 deflate stream). The writer compresses with fixed
	//Huffman codes and greedy LZ77 (3..258 byte matches, 32 KiB window) and keeps the canonical
	//stored-block frame when that is smaller, so incompressible objects do not grow; the reader
	//inflates stored (BTYPE=00), fixed Huffman (BTYPE=01) and dynamic Huffman (BTYPE=10) blocks
	//and checks the zlib header, the adler32 trailer, the exact decoded length P and the exact
	//compressed frame length. A v3 record stores the compressed length C after the 41 byte
	//legacy header (49 byte header); v1 (verbatim payload) and v2 (P123 stored-block frames)
	//containers stay readable and are rewritten as v3 by "pack"/"repack". "verify --pack"
	//accepts version 1/2/3 and reports a corrupt compressed stream as
	//"vcs_error: corrupt pack: ..." (exit 1); the pack/unpack/verify/repack output lines are
	//unchanged. "gc --pack" keeps the repack semantics (prune the unreachable loose objects,
	//then rewrite the pack with only the reachable objects); its summary line
	//"vcs_gc=ok reachable=N pruned=P packed=K[ dry_run=1]" keeps its frozen P122 fields.
	//P126: "import-git <git-dir> [--dry-run]" is the read-only git pack translation layer
	//of Ccode_vcs_gitpack: it parses real git pack/idx v2 files (SHA-1, zlib, OFS/REF
	//deltas), translates every object into a SHA-256 .code object (blob payload unchanged,
	//tree entry oids and commit tree/parent oids mapped to the 64 hex names, tag object
	//field mapped, tree/commit/tag oid recomputed), persists the mapping in
	//<repo>/.code/import.map, writes refs/imported/<branch> + refs/imported/tags/<tag> and
	//.code/imported/HEAD, and never writes .git nor an existing HEAD/refs/heads branch.
	//Not implemented: loose git objects (run git gc first), git pack writing/transport,
	//multi-pack-index/bitmap/alternates, reflog/config import, and the SHA-1 checksum
	//collision guard of a real git object store. The git read side also keeps the old
	//limitations below.
	//P127: "export-git <dir> [--ref <ref>]" is the reverse of import-git (Ccode_vcs_gitpack
	//reverse export): it translates every object reachable from refs/heads/* and refs/tags/*
	//back into the git SHA-1 world and writes a standard git repository to <dir>/.git -
	//blob payloads byte identical, tree entry object names 32 -> 20 bytes (mode text kept,
	//directory mode stays "40000"), commit tree/parent and annotated tag object fields 64 ->
	//40 hex, object ids recomputed SHA-1 bottom up, every object deflated as a standard
	//zlib stream (Ccode_vcs_pack::deflate_zlib) into .git/objects/<2>/<38>, plus
	//.git/refs/heads/*, .git/refs/tags/*, .git/HEAD and a minimal .git/config. The target
	//directory must not exist or be empty; --ref selects the branch .git/HEAD points at
	//(default: the .code HEAD branch, else master, else the first branch; P128 adds the
	//options below). Failures print "vcs_error: export git: <detail>" (exit 1) and leave the
	//target untouched because all translation/validation runs before the first write (a
	//mid-write I/O failure may leave a partial .git).
	//P128: the export always writes <dir>/.git/index too (DIRC version 2, 20 byte SHA-1
	//object names, modes 0100644/0100755 - plus 0120000/0160000 for an imported
	//symlink/gitlink tree -, stage 0, zeroed stat cache except the mode word, the HEAD tree
	//flattened into byte-order sorted paths and the trailing SHA-1); --packed-refs writes
	//every head/tag to .git/packed-refs (annotated tag "^<peeled sha1>" lines, sorted
	//header, only the HEAD branch stays loose) instead of loose refs, and --worktree
	//materializes the exported HEAD commit tree into <dir> as regular files (100644/100755
	//only; a symlink/gitlink tree is refused before the first write). The line
	//"vcs_export_git=ok objects=N refs=R head=<oid40> index=<E> worktree=<W> packed_refs=<P>"
	//reports the written object/ref counts, the exported HEAD commit and the
	//index/work tree/packed-refs flags (E is always 1). The export writes loose objects only
	//(no git pack/delta), no reflog, no remote refs, and SHA-256 git repositories are not a
	//target (git SHA-1 only).
	//P129: "pack-refs [--prune]" writes the native .code packed-refs file through
	//Ccode_vcs_refs::pack_refs: git style header "# pack-refs with: peeled fully-peeled
	//sorted", one byte sorted "<64 hex oid> <ref>" line for every refs/heads/* and
	//refs/tags/* ref (recursive) and a "^<peeled oid>" line after an annotated tag when its
	//tag object is present (best effort, no peeled tag objects are stored). An existing
	//packed file is merged and a loose ref overrides its packed value, so repeated runs are
	//idempotent and a moved branch updates its packed line. The write uses a same-directory
	//exclusive temporary file plus an atomic rename. --prune removes the loose ref files
	//whose value is now packed together with the empty ref directories (a ref changed by a
	//concurrent update is kept). The read side of Ccode_vcs_refs reads the packed file and
	//lets a loose ref override it, so rev-parse, log, branch, tag, checkout, fetch, gc and
	//export-git keep working after "pack-refs --prune"; a missing packed file is an empty
	//packed store. The command prints "vcs_pack_refs=ok refs=N pruned=P" and fails with
	//"vcs_error: no refs to pack" (exit 1) when there is neither a loose nor a packed ref.
	//P130: remote ref reads are unified on that merge. Ccode_vcs_refs exposes the
	//repository-path readers code_vcs_read_repo_ref/code_vcs_list_repo_refs (loose ref file
	//first, then <repo>/.code/packed-refs, '^' peel lines skipped) and its own
	//read_ref_value/ref_exists/list_refs/walk_refs delegate to them. Ccode_vcs_remote reads
	//every remote ref through the same helpers: fetch enumerates the packed heads/tags,
	//push resolves the packed old branch/tag value before the non-fast-forward or tag
	//conflict decision (a packed-only old value used to read as "none" and bypass the guard),
	//and a remote HEAD whose target ref is packed-only counts as born, so push does not
	//re-point it. The frozen output lines are unchanged; only the ref store is merged.
	//P131: "branch -d|-D <name>" and "tag -d <name>" delete refs through
	//Ccode_vcs_refs::delete_ref, which removes the loose ref file and rewrites
	//.code/packed-refs atomically without the target entry (the "^<peeled>" line of an
	//annotated tag goes with it, every other byte/line stays), removes the empty ref
	//directories and the ref's own reflog file, and reports a missing ref instead of
	//silently succeeding. "branch -d" refuses the checked out branch and a tip that is not
	//an ancestor of HEAD ("branch not fully merged", exit 1, with a -D hint on stderr);
	//"branch -D" skips the merge test but still refuses the checked out branch. Delete
	//prints "vcs_branch_delete=ok name=<b>" / "vcs_tag_delete=ok name=<tag>".
	//P132: the remote object transport reads the remote pack too. fetch/clone enumerate
	//every entry of <remote>/.code/objects.pack.idx (VSPK container versions 1/2/3 are
	//accepted; a missing index/pack half, a bad header or a malformed index entry is a
	//"vcs_error: ..." + exit 1) and decode the payloads through the loose-first/pack-fallback
	//object store reader (P121/P123/P124), so a remote folded by "gc --pack"/"pack --prune"
	//is fetchable and clonable without a manual "unpack"; the received objects become loose
	//objects (no pack container is transported). The P132 push keeps writing loose files and
	//never rewrites the remote pack: an object that only the remote pack already holds still
	//gets a loose copy (the read side prefers loose), so a packed-only remote accepted a
	//fast-forward push (P136 changes that write side; see below). fetch --prune deletes the
	//stale tracking refs through
	//Ccode_vcs_refs::delete_ref (loose + packed-refs, reflog and empty directories; each
	//deleted ref prints "vcs_fetch_prune_line <full ref name>"), and --tags --prune also
	//deletes the local refs/tags/* refs the remote no longer has (git --prune-tags
	//semantics: a local-only tag is pruned too, so the combination is opt-in and broad).
	//The frozen fetch line keeps "tags=T pruned=P"; pruned now also counts the pruned tags.
	//P133: "push <remote> <branch> --force-with-lease" guards the forced single branch update
	//with the local tracking ref refs/remotes/<remote>/<branch>. The remote old value is the
	//P130 loose+packed read and the expected value is the tracking ref read through the same
	//merge (no tracking value = the lease expects "none"). An exact match skips the
	//non-fast-forward check and overwrites the remote branch through the same lock+rename,
	//keeping the frozen "vcs_push=ok remote=<name> branch=<b> from=<old> to=<new> objects=<n>"
	//line; any mismatch is "vcs_error: failed to push some refs (stale info)" + exit 1 with no
	//object/ref written. "--all"/"--tags" take no option, so their combination with
	//--force-with-lease is a usage error (the lease covers one branch); without the option the
	//branch push keeps its fast-forward-only behavior. The guard is a read-compare-write like
	//the non-ff check, not an atomic compare-and-swap.
	//P135: the repository layer moved into Ccode_vcs_repo: find_repo (parent search for
	//.code), find_index_repo (.git or .code, used by the two index commands), sync_repo
	//(publish cwd/repo_root/repo_dir into every worker), init [--bare] (argument parse +
	//code_vcs_init_bare_repo skeleton, which stays in the P118 remote worker), read-tree/
	//ls-files (index path resolution; the index bytes stay in Ccode_vcs_index) and the
	//repository rooted path half of add. This class keeps one line delegates find_repo/
	//find_index_repo/sync_repo (the other workers call them through the command object)
	//and cmd_init/cmd_read_tree/cmd_ls_files (P141 moves the add side of that list into
	//Ccode_vcs_work, which calls Ccode_vcs_repo::add_path directly), so no command line,
	//output byte or exit code changes; Ccode_vcs_repo holds no state of its own, it reads
	//and writes the Ccode_vcs cwd/repo_root/repo_dir fields exactly like the pre-split
	//code did.
	//P136: the push write side maintains a packed remote. After a fully successful push the
	//transport folds the remote loose object store into <remote>/.code/objects.pack when the
	//remote already owns a pack pair (Ccode_vcs_remote::cmd_push calls
	//code_vcs_pack_merge_repo of code_vcs_pack.h on the remote .code, so no local repository
	//state is touched): the P121/P123/P124 readers verify and decode the old pack, the
	//version 3 writer rebuilds the cumulative pack + index with the union of the old records
	//and every loose object, the pair is replaced through same directory temporary files +
	//rename (pack first, then index) and only then the folded loose files and empty fan
	//directories are deleted. A remote without a pack file is left untouched (push never
	//creates a pack). The push summary lines keep their frozen P118/P122 fields and append
	//"packed=P" (P = remote loose object files folded by this push, 0 without a remote pack);
	//a corrupt/incomplete pair or a failed write is "vcs_error: remote pack update failed:
	//<detail>" + exit 1 with the pushed objects/refs kept but no "vcs_push=ok" line.
	//--all/--tags fold once after the last ref and only when no ref was refused. The remote
	//pack is rewritten in full (no incremental append), and a failure between the pack and
	//the index rename leaves the documented two-rename window of the pack writer open.
	//P137: the revision resolution and history command entry points moved into
	//Ccode_vcs_rev: it owns cmd_rev_parse (the ref grammar itself stays in
	//Ccode_vcs_refs::resolve_rev), while cmd_log/cmd_rev_list are one line forwards
	//through it to the P115 Ccode_vcs_commit worker, which keeps the only first-parent
	//walk and --max-count parse. The command object keeps three thin delegates, so every
	//frozen output line and exit code is unchanged.
	//P138: the object read/write command entry points moved into Ccode_vcs_object:
	//hash-object [-w] <file> (whole-file blob build/hash and the optional raw object store),
	//cat-file -t|-p <sha> (full 64 hex name or Ccode_vcs_refs::resolve_rev revision, raw
	//object read through Ccode_vcs_odb::read_object with its loose-first/pack fallback, type
	//print or binary payload stream with the frozen stderr line) and write-tree (the
	//Ccode_vcs_tree::write_index_tree tree object build with nested directories). The three
	//command bodies moved verbatim with the member accesses rewritten to the Ccode_vcs
	//argument; this class keeps cmd_hash_object/cmd_cat_file/cmd_write_tree as one line
	//delegates, so every output byte, stderr line and exit code stays unchanged.
	//P139: the branch/tag/packed-refs command entry points moved into Ccode_vcs_branch:
	//branch [<name> [<rev>]] (list refs/heads with the checked out " *" marker, create
	//through the Ccode_vcs_refs lock file + rename), branch -d|-D <name> (the checked out
	//branch is always refused, -d also refuses a not fully merged tip through the
	//Ccode_vcs_commit ancestor walk, the delete is Ccode_vcs_refs::delete_ref), tag
	//[<name> [<rev>]] [-m <message>] (list and peel refs/tags, lightweight ref or a
	//git-format annotated "tag" object through Ccode_vcs_odb, tag -d through delete_ref) and
	//pack-refs [--prune] (option parse + Ccode_vcs_refs::pack_refs). The command bodies and
	//the two static delete helpers moved verbatim with the member accesses rewritten to the
	//Ccode_vcs argument; this class keeps cmd_branch/cmd_tag/cmd_pack_refs as one line
	//delegates, so every output line, stderr line and exit code stays unchanged.
	//P140: the reflog/reset command entry points moved into Ccode_vcs_history: reflog
	//[show] [--limit N] (HEAD reflog primary, current branch reflog fallback/supplement
	//deduplicated by the old/new/ident/subject key, newest N --limit lines, the frozen
	//"vcs_reflog_line ..." / "vcs_reflog=ok entries=N" lines) and reset
	//[--soft|--mixed|--hard] [<rev>] (update_ref_atomic last with the "reset: moving to
	//<rev>" reflog message, --mixed Ccode_vcs_tree::save_index, --hard
	//Ccode_vcs_tree::materialize_files plus old tracked file deletion, refused while
	//MERGE_HEAD/CHERRY_PICK_HEAD/REBASE_HEAD exists). The two command bodies and their
	//file-local reflog entry key helper moved verbatim with the member accesses rewritten
	//to the Ccode_vcs argument; this class keeps cmd_reflog/cmd_reset as one line
	//delegates, so every output line, stderr line and exit code stays unchanged.
	//P141: the add command body (argument count/path existence guard, repository
	//rooted/relative staging through Ccode_vcs_repo::add_path + Ccode_vcs_tree, the
	//P113/P114 conflict stage rewrite through Ccode_vcs_status::save_add_index and the
	//frozen "vcs_add_line <oid> <path>"/"vcs_add=ok added=N" output) and the command layer
	//commit/checkout wrappers with their P117 cherry-pick/rebase stop guards moved into
	//Ccode_vcs_work; this class keeps cmd_add/cmd_commit/cmd_checkout as one line
	//delegates, so every output line, stderr line and exit code stays unchanged. The
	//MERGE_HEAD guard of commit and the dirty work tree/MERGE_HEAD guards of checkout stay
	//in the P115 Ccode_vcs_commit/Ccode_vcs_tree workers.
	//P147: the read-only .gitmodules listing worker Ccode_vcs_submodule adds the "submodule"
	//command (one "vcs_submodule_line <name> <path> <url>" per [submodule "<name>"] section
	//sorted by path, then "vcs_submodule=ok count=N"; no .gitmodules is count=0 and a
	//malformed file is "vcs_error: invalid .gitmodules: ..." exit 1). The same worker exports
	//code_vcs_is_gitlink_oid, the P146 zero padded SHA-1 placeholder test, and the status
	//worker uses it for the gitlink porcelain rule: an index 160000 entry (DIRC mode or the
	//placeholder name) prints the "_M <path>" work tree column when the submodule path is
	//not materialized, is treated as present once a directory exists (its contents are not
	//recursed or reported), is "_M" for a regular work tree file, and keeps the normal X
	//column; ordinary untracked paths stay "??". checkout/materialize_files skip a gitlink
	//target (no blob read, no directory/file created, no error, the placeholder entry stays
	//in .code/index) and checkout_dirty ignores gitlink paths, so an uninitialized
	//submodule neither fails the checkout nor looks deleted; reset --hard and clone inherit
	//the skip through materialize_files. The tree writer still has no mode model, so the
	//placeholder line a checkout leaves in the text L1 index is written back by write-tree
	//as a 100644 entry with the placeholder object name; P148: the text index *reader*
	//synthesizes the real 0160000 mode for that placeholder object name, so ls-files
	//(--stage too) shows 160000 for it exactly like a DIRC entry, while write-tree keeps
	//its 100644 tree entry.
	//Not implemented: index v2/stat cache of the .code repository (its index is text L1),
	//executable-bit modes in the .code index (always 100644), .git interoperability of the
	//.code commands, index-side deletions written by a CLI command (rm),
	//branch rename, fsck, rename detection, CRLF conflict
	//markers, MERGE_MODE and interactive rebase (rebase --onto/--autosquash/--autostash are
	//not supported; rebase replays one linear first-parent chain and skips no empty commit).
	//Remote network transport, packfile transport/negotiation (P132 decodes a remote
	//objects.pack into loose objects instead of transporting the container; P136 folds the
	//pushed loose objects into an existing remote pack by rewriting it in full, there is no
	//incremental append or negotiation), refspec configuration/wildcards, plain --force push
	//(P133 --force-with-lease covers one branch), remote ref deletion on the push side
	//(push --delete) are not implemented. Branch/tag deletion does not append a HEAD reflog
	//entry (the branch's own reflog file is deleted with the ref), and a packed-refs delete is
	//not protected by a cross-process lock against a concurrent pack-refs.
	class Ccode_vcs : public Object
	{
	public:
		std::string cwd;//process working directory, normalized
		std::string repo_root;//work tree that holds .code, empty when not found
		std::string repo_dir;//<repo_root>/.code
		Ccode_vcs_repo repo;//repository discovery/init/path publication worker (P135)
		Ccode_vcs_odb odb;//object store engine (object bytes/oid helpers)
		Ccode_vcs_refs refs;//refs/HEAD/revision layer (delegates object reads to odb)
		Ccode_vcs_index index;//read side of a git index / text L1 index (P112)
		Ccode_vcs_tree tree;//tree object + index/work tree materialization worker (P115)
		Ccode_vcs_commit commit;//commit identity/payload/parent chain worker (P115)
		Ccode_vcs_rev rev;//revision resolution + history command entry worker (P137)
		Ccode_vcs_object object;//object read/write command entry worker (P138)
		Ccode_vcs_branch branch;//branch/tag/pack-refs command entry worker (P139)
		Ccode_vcs_history history;//reflog/reset command entry worker (P140)
		Ccode_vcs_work work;//add/commit/checkout command entry worker (P141)
		Ccode_vcs_merge merge;//three-way merge engine and merge state worker (P116)
		Ccode_vcs_remote remote;//local path remote protocol worker (P118)
		Ccode_vcs_gc gc;//reachability walk + loose object prune worker (P119)
		Ccode_vcs_status status;//status + merge-stage conflict state worker (P120)
		Ccode_vcs_diff diff;//line diff writer worker (P120)
		Ccode_vcs_pack pack;//pack/unpack/verify worker (P121)
		Ccode_vcs_gitpack gitpack;//read-only git pack import worker (P126)
		Ccode_vcs_submodule submodule;//read-only .gitmodules listing worker (P147)
		Ccode_vcs_transport transport;//url bundle clone transport worker (P166)
	public:
		Ccode_vcs();
		~Ccode_vcs();
		int my_init(void *p = nullptr);
		int run(std::vector<std::string> &args);//sub command dispatcher: 0 ok / 1 fail
		void sync_repo();//publish repo_dir/cwd to the odb/refs/index/tree/commit/merge/remote/gc and status/diff workers (thin: Ccode_vcs_repo::sync_repo)
		size_t my_size() { return sizeof(Ccode_vcs); }
	public://sub commands
		int cmd_init(std::vector<std::string> &args);//init [--bare] [dir] (thin: Ccode_vcs_repo::cmd_init)
		int cmd_hash_object(std::vector<std::string> &args);//hash-object [-w] <file> (thin: Ccode_vcs_object)
		int cmd_cat_file(std::vector<std::string> &args);//cat-file -t|-p <sha> (thin: Ccode_vcs_object)
		int cmd_rev_parse(std::vector<std::string> &args);//rev-parse <rev> (thin: Ccode_vcs_rev)
		int cmd_status(std::vector<std::string> &args);
		int cmd_write_tree(std::vector<std::string> &args);//write-tree (thin: Ccode_vcs_object)
		int cmd_add(std::vector<std::string> &args);//add <path>... (thin: Ccode_vcs_work)
		int cmd_commit(std::vector<std::string> &args);//commit -m <msg> [-a] (thin: Ccode_vcs_work -> Ccode_vcs_commit)
		int cmd_log(std::vector<std::string> &args);//log (thin: Ccode_vcs_rev -> Ccode_vcs_commit)
		int cmd_diff(std::vector<std::string> &args);
		int cmd_rev_list(std::vector<std::string> &args);//rev-list [--max-count N] (thin: Ccode_vcs_rev -> Ccode_vcs_commit)
		int cmd_branch(std::vector<std::string> &args);//branch [<name> [<rev>]] | -d|-D <name> (thin: Ccode_vcs_branch)
		int cmd_tag(std::vector<std::string> &args);//tag [<name> [<rev>]] [-m <message>] | -d <name> (thin: Ccode_vcs_branch)
		int cmd_checkout(std::vector<std::string> &args);//checkout <branch|commit> (thin: Ccode_vcs_work -> Ccode_vcs_tree)
		int cmd_merge(std::vector<std::string> &args);
		int cmd_cherry_pick(std::vector<std::string> &args);
		int cmd_rebase(std::vector<std::string> &args);
		int cmd_read_tree(std::vector<std::string> &args);//read-tree [--index <path>] (thin: Ccode_vcs_repo::cmd_read_tree)
		int cmd_ls_files(std::vector<std::string> &args);//ls-files [--stage] (thin: Ccode_vcs_repo::cmd_ls_files)
		int cmd_remote(std::vector<std::string> &args);
		int cmd_fetch(std::vector<std::string> &args);
		int cmd_push(std::vector<std::string> &args);
		int cmd_clone(std::vector<std::string> &args);
		int cmd_reflog(std::vector<std::string> &args);//reflog [show] [--limit N] (thin: Ccode_vcs_history)
		int cmd_reset(std::vector<std::string> &args);//reset [--soft|--mixed|--hard] [<rev>] (thin: Ccode_vcs_history)
		int cmd_gc(std::vector<std::string> &args);
		int cmd_pack(std::vector<std::string> &args);
		int cmd_unpack(std::vector<std::string> &args);
		int cmd_verify(std::vector<std::string> &args);
		int cmd_repack(std::vector<std::string> &args);
		int cmd_pack_refs(std::vector<std::string> &args);//pack-refs [--prune] (thin: Ccode_vcs_branch)
		int cmd_import_git(std::vector<std::string> &args);
		int cmd_export_git(std::vector<std::string> &args);
		int cmd_submodule(std::vector<std::string> &args);//submodule (thin: Ccode_vcs_submodule)
		int cmd_export_bundle(std::vector<std::string> &args);//export-bundle <dir> (thin: Ccode_vcs_transport)
		int cmd_help();
	public://repository helpers (P135: Ccode_vcs_repo)
		bool find_repo();//search cwd and its parents for a .code directory (thin: Ccode_vcs_repo::find_repo)
		bool find_index_repo();//search cwd and its parents for a .git or .code directory (thin: Ccode_vcs_repo)
	public://merge state helpers (P113/P114, shared by add/status/merge --continue)
		int merge_index_stages(std::map<std::string, unsigned int> &stages);//thin: Ccode_vcs_status
	};
}

using namespace n_code_vcs;

#endif
