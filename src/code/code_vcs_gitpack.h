#ifndef CODE_VCS_GITPACK_H
#define CODE_VCS_GITPACK_H

#include "object/object.h"
#include <string>
#include <vector>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the import-git entry point

	//P126: read-only git pack (SHA-1 world) -> .code object (SHA-256) translation layer.
	//"import-git" never writes .git; it only reads a real git repository and writes .code.
	//"export-git" (P127/P128) is the reverse direction and writes a fresh standard git repository.
	//read side (<git-dir>/objects/pack/*.idx v2 + the matching *.pack):
	//  - idx v2: magic FF 74 4F 63, u32 BE version 2, 256 x u32 BE fan-out, 20 byte SHA-1 oid
	//    table (strictly ascending), u32 BE CRC32 table, u32 BE 32 bit offset table (bit 31
	//    set = index into the 64 bit offset table), 64 bit offset table, 20 byte SHA-1 of
	//    the pack and 20 byte SHA-1 of the index. The index checksum, the pack checksum
	//    field (which must equal the pack trailer), the exact file size, the fan-out/oid
	//    order and every object CRC32 are validated before any .code byte is written;
	//  - pack: "PACK", u32 BE version 2 (3 is tolerated with the same layout), u32 BE
	//    object count (must equal the idx count), then per object a "<type/size varint>"
	//    header (type 1=commit, 2=tree, 3=blob, 4=tag, 6=OFS_DELTA, 7=REF_DELTA) and one
	//    zlib (RFC1950) stream. OFS_DELTA carries a negative base offset varint, REF_DELTA a
	//    20 byte base object name; delta payloads are copy/insert instruction streams that
	//    rebuild the final payload recursively (delta depth and cycle guarded). Every zlib
	//    stream is inflated through Ccode_vcs_pack::inflate_zlib, the inflated size is the
	//    declared size, the entry offsets are contiguous from offset 12 to pack size - 20
	//    and the pack/idx object counts agree, so a corrupted pack or index is rejected
	//    with "invalid git pack: <detail>" and exit code 1.
	//translation (write side, only under <repo>/.code):
	//  - every pack object becomes the SHA-256 content address of the git envelope
	//    "<type> <size>\0<payload>" and is written as the loose object
	//    .code/objects/<sha256[0:2]>/<sha256[2:]> (an existing file is skipped: the same
	//    name always means the same bytes);
	//  - a blob payload stays byte identical; a tree entry "<mode> <name>\0<20 byte oid>"
	//    keeps its mode text and name and gets the 32 byte mapped oid (the directory mode
	//    text "40000" stays "40000"); commit "tree "/"parent " header oids (40 hex) are
	//    replaced by the mapped 64 hex value and every other commit byte (author,
	//    committer, extra headers, message) is kept; a tag "object" oid is mapped and every
	//    other tag byte is kept; the oid of a tree/commit/tag is recomputed over the
	//    translated payload, a blob keeps its identity;
	//  - dependencies are translated bottom up (blob -> tree -> commit/tag) by the same
	//    recursive walk, so a tree/commit/tag never refers to an unmapped object; a missing
	//    dependency, a delta cycle, an unknown mode/type or a malformed payload fail with
	//    "invalid git pack: <detail>" (exit 1);
	//  - P146: a tree entry with mode "160000" is a gitlink (submodule): its object name is
	//    a commit of another repository, so the target object is normally absent from the
	//    imported pack and is NOT translated. .code keeps the 20 byte git object name as the
	//    first 40 hex chars of a 32 byte placeholder and appends 12 zero bytes (64 hex = 40
	//    hex + 24 '0'); the dependency check of that entry is skipped, no placeholder object
	//    is stored in the object database, and the object count stays the number of pack
	//    objects that were really translated;
	//  - the SHA-1 -> SHA-256 mapping persists in .code/import.map as one
	//    "<40 hex sha1> <64 hex sha256>" line per object (sha1 order, atomic rewrite); on a
	//    repeated import a mapped object whose loose file exists is trusted and not
	//    translated again, so the reported object count stays flat and no object file is
	//    rewritten;
	//  - refs: every .git refs/heads/<branch> (loose and packed-refs) is written as
	//    .code/refs/imported/<branch> pointing at the translated commit, every
	//    refs/tags/<tag> as .code/refs/imported/tags/<tag> pointing at the translated tag
	//    object (annotated tag) or target object (lightweight tag), and .code/imported/HEAD
	//    records "ref: refs/imported/<branch>\n" (or a bare translated oid when the git
	//    HEAD is detached); an existing .code/HEAD and existing refs/heads/* branches are
	//    never overwritten. When the command has to create .code itself it additionally
	//    creates the compatibility ref .code/refs/heads/imported/<branch> (only when that
	//    file does not exist yet) and points the freshly created .code/HEAD at
	//    refs/imported/<branch>, so "log" and "checkout imported/<branch>" consume the
	//    imported history immediately.
	//output: "vcs_import_git=ok objects=N trees=T commits=C tags=G refs=R map=<path>" where
	//objects counts the unique translated pack objects and refs the imported heads+tags.
	//"--dry-run" parses and validates every pack and prints
	//"vcs_import_git=ok objects=N dry_run=1" without writing a single file. A missing pack
	//or empty repository, an unreadable .code target and every corrupt index/pack fail with
	//exit 1; the pack parse/validation completes before the first write, so a corrupt pack
	//never leaves a partial import behind.
	//missing behavior: loose .git objects are ignored (run "git gc" or "git repack" first),
	//no multi-pack-index/bitmap/alternates/commit-graph, no .git write ever, no SHA-1
	//collision guard, one in-memory decode of the whole pack (pack <= 512 MiB, one decoded
	//object <= 64 MiB, total decoded payload bytes <= 1 GiB), no tag peeling beyond the
	//direct tag object, no reflog/config import, no remote refs, no automatic work tree
	//checkout of the imported branch, and no .gitmodules/recursive submodule import (a
	//gitlink is kept as the zero padded placeholder only, see P146 above).
	//P127: "export-git <dir> [--ref <ref>]" is the reverse direction: it writes a standard git
	//repository (<dir>/.git) out of the current .code repository. Every object reachable from
	//refs/heads/* and refs/tags/* is translated back into the git SHA-1 world - a blob payload
	//stays byte identical, a tree entry "<mode> <name>\0<32 byte sha256>" becomes
	//"<mode> <name>\0<20 byte sha1>" (the mode text is kept, the directory mode stays
	//"40000"), commit "tree "/"parent " and annotated tag "object" fields go 64 hex -> 40 hex
	//and every other byte (author/committer, extra headers, tagger, message) is untouched.
	//P146: a .code tree entry with mode "160000" is translated without reading a target
	//object: the placeholder's first 40 hex chars are the git object name and the remaining
	//24 hex chars must be zero, so the translated tree keeps "160000 <name>\0<20 byte sha1>";
	//the gitlink target commit is not part of the exported object set.
	//Dependencies are translated bottom up and the git object id is recomputed as the SHA-1 of
	//"<type> <size>\0<payload>", so a tree/commit/tag never embeds an untranslated name. The
	//repository is written with standard git layout: every object as the zlib (RFC1950)
	//stream of its envelope under .git/objects/<sha1[0:2]>/<sha1[2:]>
	//(Ccode_vcs_pack::deflate_zlib, the same encoder as the P124 pack writer), refs/heads/*,
	//refs/tags/*, .git/HEAD ("ref: refs/heads/<branch>", or a detached 40 hex oid for a
	//tags-only history) and a minimal .git/config with repositoryformatversion=0,
	//filemode=true, bare=false. The target directory must not exist or be empty; --ref picks
	//the branch HEAD points at (default: the .code HEAD branch, else master, else the first
	//branch). All objects are translated (and the whole history validated: type line of
	//trees/commits/tags, per-object SHA-256 identity) before the first .git byte is written;
	//a mid-write I/O failure can leave a partial .git but the translation phase never does.
	//P128: the export also writes the git index and gains the work tree / packed-refs
	//options: "export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]" (P144 adds
	//--no-stat, see below).
	//  - <dir>/.git/index is always written (not opt-in) as a standard DIRC version 2 index
	//    (Ccode_vcs_index::save_binary_index): one entry per file of the exported HEAD
	//    commit tree (the tree is recursed; directory entries never enter the index), 20
	//    byte SHA-1 object names (the export target is always a SHA-1 repository), git index
	//    modes 0100644/0100755 - and 0120000/0160000 for a symlink/gitlink carried by an
	//    imported tree -, stage 0, P144 stat cache words (zero by default, real work tree
	//    stat with --worktree; see below), the path with its 12 bit length, NUL padding to
	//    a multiple of 8 bytes and the trailing 20 byte SHA-1 checksum; paths are the raw
	//    '/' path bytes sorted like git (byte order), not the tree base-name order, so
	//    "a.txt" sorts before "a/x";
	//  - --packed-refs writes <dir>/.git/packed-refs (sorted, standard "# pack-refs with:
	//    peeled fully-peeled sorted" header) with one "<sha1> <ref>" line per refs/heads/*
	//    and refs/tags/* and one "^<peeled sha1>" line after every annotated tag (the tag
	//    chain is peeled to its first non-tag object); only the HEAD branch keeps a loose
	//    ref then, so the symbolic .git/HEAD resolves without relying on a newer packed-ref
	//    backend, and a tags-only detached HEAD needs no loose ref at all;
	//  - --worktree materializes the exported HEAD commit tree into <dir> as regular files
	//    (temporary file + atomic rename, the executable bit on POSIX). A tree that carries
	//    a symlink is refused before the first write (only 100644/100755 files can be
	//    materialized), and a ".git"/".code" path or a host separator smuggled into a name
	//    is refused too; P146: a gitlink (160000) is not refused - the path is skipped and
	//    only its DIRC 0160000 entry (zeroed stat cache) is written; the index is written
	//    after the materialization so it always describes the files that are present.
	//P144: the index stat cache has a policy option. "export-git <dir> [--ref <ref>]
	//[--packed-refs] [--worktree] [--no-stat]" defaults to the real stat of every
	//materialized work tree file when --worktree is given: ctime/mtime (seconds +
	//nanoseconds), dev, ino, uid, gid and size are read after the file is written, so git
	//status matches its stat cache and does not rehash the whole work tree. Windows uses
	//GetFileAttributesExA (creation time -> ctime, last write time -> mtime, FILETIME
	//100 ns precision; dev/ino/uid/gid 0 like Git for Windows, size truncated to u32);
	//POSIX uses stat() (st_ctim/st_mtim, real device/inode/owner ids). --no-stat keeps the
	//P128 all zero stat cache (the byte compatible legacy index) and is also what an
	//export without --worktree writes, because no work tree file exists to stat. A stat
	//failure fails the export ("can not stat work tree file: <path>").
	//Output: "vcs_export_git=ok objects=N refs=R head=<oid40> index=<E> worktree=<W>
	//packed_refs=<P> stat=real|zero" (E=1, W/P 0/1, stat=real only with --worktree and
	//without --no-stat; the P127/P128 prefix and field order are preserved and stat is
	//appended); every failure prints "vcs_error: export git: <detail>" and exits 1.
	//Not implemented on the export side: a packed git pack (objects are written loose only),
	//delta encoding, reflogs and work tree config beyond the three core keys, refs/remotes
	//and other ref namespaces, signed tag verification, SHA-256 git repositories (the export
	//target is always SHA-1), symlink work tree materialization, a packed-refs writer for
	//the .code side and .gitmodules/submodule metadata. The index stat cache is a one shot
	//snapshot (no racy-git timestamp guard, no assume-unchanged/fsmonitor and no index
	//refresh), and the index reader drops the stat words again; only export-git writes them.
	//P146: gitlink support is a first step only. import keeps the 160000 tree entry as the
	//zero padded placeholder, export writes the recovered tree entry and the DIRC 0160000
	//index entry, and --worktree skips the path. Not implemented: .gitmodules content,
	//recursive submodule import/export, gitlink work tree materialization, submodule
	//semantics in checkout/status/merge/diff, and a placeholder that is a real content
	//address (the 24 zero hex tail only collides with a true SHA-256 with probability
	//2^-96, and it is never interpreted for a mode other than 160000).
	class Ccode_vcs_gitpack : public Object
	{
	public:
		std::string cwd;//process working directory, published by Ccode_vcs
		std::string repo_root;//work tree that holds .code, published by Ccode_vcs
		std::string repo_dir;//<repo_root>/.code, published by Ccode_vcs
	public:
		Ccode_vcs_gitpack();
		~Ccode_vcs_gitpack();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ccode_vcs_gitpack); }
	public:
		int cmd_import_git(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs import-git <git-dir> [--dry-run]
		int cmd_export_git(std::vector<std::string> &args, Ccode_vcs &vcs);//vcs export-git <dir> [--ref <ref>] [--packed-refs] [--worktree] [--no-stat]
	};
}

using namespace n_code_vcs;

#endif
