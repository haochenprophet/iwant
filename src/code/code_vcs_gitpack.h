#ifndef CODE_VCS_GITPACK_H
#define CODE_VCS_GITPACK_H

#include "object/object.h"
#include <string>
#include <vector>

namespace n_code_vcs {

	class Ccode_vcs;//command object, forward declared for the import-git entry point

	//P126: read-only git pack (SHA-1 world) -> .code object (SHA-256) translation layer.
	//the command never writes .git; it only reads a real git repository and writes .code.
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
	//direct tag object, no reflog/config import, no remote refs, and no automatic work tree
	//checkout of the imported branch.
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
	};
}

using namespace n_code_vcs;

#endif
