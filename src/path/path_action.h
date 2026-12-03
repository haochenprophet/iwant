#ifndef PATH_ACTION_H
#define PATH_ACTION_H

#include "action/action_type.h"

// Cpath command bits (round 9).  Every value is a single BITn of ACTION_T,
// matching the repository convention for new action tables.
namespace n_path {

	enum class PathAtcionClass
	{
		none = 0,
		parse = 1,
		transform = 2,
		url = 3,
		fs = 4,
		match = 5,
		list = 6,
		help = 7,
		create = 8,
		remove = 9,
		modify = 10,
		walk = 11,
	};

	enum class PathAtcion : unsigned long long
	{
		none = 0,
		detect = 1ull << 0,
		is_abs = 1ull << 1,
		is_rel = 1ull << 2,
		is_url = 1ull << 3,
		root = 1ull << 4,
		split = 1ull << 5,
		components = 1ull << 6,
		dirname = 1ull << 7,
		basename = 1ull << 8,
		ext = 1ull << 9,
		stem = 1ull << 10,
		normalize = 1ull << 11,
		join = 1ull << 12,
		relpath = 1ull << 13,
		equal = 1ull << 14,
		parent = 1ull << 15,
		ancestors = 1ull << 16,
		urlparse = 1ull << 17,
		url_to_path = 1ull << 18,
		path_to_url = 1ull << 19,
		resolve = 1ull << 20,
		ftp_norm = 1ull << 21,
		ftp_parent = 1ull << 22,
		http_norm = 1ull << 23,
		absolute = 1ull << 24,
		canonical = 1ull << 25,
		expand = 1ull << 26,
		exists = 1ull << 27,
		isfile = 1ull << 28,
		isdir = 1ull << 29,
		within = 1ull << 30,
		same = 1ull << 31,
		match = 1ull << 32,
		hasext = 1ull << 33,
		list = 1ull << 34,
		help = 1ull << 35,
		// Stage 2: query / show (round 11).
		stat = 1ull << 36,
		size = 1ull << 37,
		mtime = 1ull << 38,
		atime = 1ull << 39,
		type = 1ull << 40,
		attrs = 1ull << 41,
		show = 1ull << 42,
		volume = 1ull << 43,
		disk_free = 1ull << 44,
		is_link = 1ull << 45,
		readlink = 1ull << 46,
		// Stage 2: create (round 12).
		mkdir = 1ull << 47,
		mkdirs = 1ull << 48,
		touch = 1ull << 49,
		create_empty = 1ull << 50,
		temp_path = 1ull << 51,
		// Stage 2: delete (round 13).
		remove_file = 1ull << 52,
		remove_dir = 1ull << 53,
		remove_tree = 1ull << 54,
		// Stage 2: modify (round 14).
		set_readonly = 1ull << 55,
		set_hidden = 1ull << 56,
		set_times = 1ull << 57,
		symlink = 1ull << 58,
		rename = 1ull << 59,
		// Stage 2: walk/show tree (round 15).
		find = 1ull << 60,
		tree = 1ull << 61,
		du = 1ull << 62,
		list_detail = 1ull << 63,
	};

} // namespace n_path
using namespace n_path;

#define PATH_DETECT_HELP "detect <path>: print windows|posix"
#define PATH_IS_ABS_HELP "is-abs <path>: print 1|0"
#define PATH_IS_REL_HELP "is-rel <path>: print 1|0"
#define PATH_IS_URL_HELP "is-url <text>: print 1|0"
#define PATH_ROOT_HELP "root <path>: print root prefix"
#define PATH_SPLIT_HELP "split <path>: root/drive/unc/extended/absolute/base/ext/comps"
#define PATH_COMPONENTS_HELP "components <path>: one component per line"
#define PATH_DIRNAME_HELP "dirname <path>: lexical dirname"
#define PATH_BASENAME_HELP "basename <path>: last component"
#define PATH_EXT_HELP "ext <path>: extension including dot"
#define PATH_STEM_HELP "stem <path>: basename without extension"
#define PATH_NORMALIZE_HELP "normalize <path> [--windows|--posix]: lexical normalization"
#define PATH_JOIN_HELP "join <base> <ref> [--windows|--posix]: lexical concatenation"
#define PATH_RELPATH_HELP "relpath <target> <base>: relative path"
#define PATH_EQUAL_HELP "equal <a> <b>: case-insensitive on Windows, exact on POSIX"
#define PATH_PARENT_HELP "parent <path>: dirname with root self-containment"
#define PATH_ANCESTORS_HELP "ancestors <path>: parents up to the root"
#define PATH_URLPARSE_HELP "url-parse <url>: scheme/authority/path/decoded/strip"
#define PATH_URL_TO_PATH_HELP "url-to-path <url> [--posix]: file URL to filesystem path"
#define PATH_PATH_TO_URL_HELP "path-to-url <path> [--posix]: filesystem path to file URL"
#define PATH_RESOLVE_HELP "resolve <base> <ref>: RFC 3986 reference resolution"
#define PATH_FTP_NORM_HELP "ftp-norm <path>: FTP path normalization"
#define PATH_FTP_PARENT_HELP "ftp-parent <path>: FTP CDUP directory"
#define PATH_HTTP_NORM_HELP "http-norm <path>: RFC 3986 dot-segment removal"
#define PATH_ABSOLUTE_HELP "absolute <path>: lexical absolute path from cwd"
#define PATH_CANONICAL_HELP "canonical <path>: realpath for existing paths"
#define PATH_EXPAND_HELP "expand <path>: expand ~ and environment variables"
#define PATH_EXISTS_HELP "exists <path>: print 1|0"
#define PATH_ISFILE_HELP "is-file <path>: print 1|0"
#define PATH_ISDIR_HELP "is-dir <path>: print 1|0"
#define PATH_WITHIN_HELP "within <child> <parent>: component-boundary containment"
#define PATH_SAME_HELP "same <a> <b>: same canonical path"
#define PATH_MATCH_HELP "match <pattern> <text> [ci]: glob match"
#define PATH_MATCH_PATH_HELP "match-path <pattern> <path> [posix] [ci]: path glob with **"
#define PATH_HASEXT_HELP "has-ext <path> <exts>: extension set check"
#define PATH_LIST_HELP "list <dir> [term] [recursive]: list files into stdout"
#define PATH_HELP_HELP "help: print this catalog"
#define PATH_STAT_HELP "stat <path>: type/size/times/attributes"
#define PATH_SIZE_HELP "size <path>: file size in bytes"
#define PATH_MTIME_HELP "mtime <path>: modification time (unix seconds)"
#define PATH_ATIME_HELP "atime <path>: access time (unix seconds)"
#define PATH_TYPE_HELP "type <path>: file|dir|link|missing"
#define PATH_ATTRS_HELP "attrs <path>: raw file attribute bits (hex)"
#define PATH_SHOW_HELP "show <path>: absolute/canonical/type/size/times/volume/url"
#define PATH_VOLUME_HELP "volume <path>: volume root"
#define PATH_DISK_FREE_HELP "disk-free <path>: available bytes on the volume"
#define PATH_IS_LINK_HELP "is-link <path>: print 1|0"
#define PATH_READLINK_HELP "readlink <path>: resolved link target (error when not a link)"
#define PATH_MKDIR_HELP "mkdir <dir>: create one directory (fails when it exists)"
#define PATH_MKDIRS_HELP "mkdirs <dir>: create a directory chain (idempotent for dirs)"
#define PATH_TOUCH_HELP "touch <file>: create empty or update times (content preserved)"
#define PATH_CREATE_EMPTY_HELP "create-empty <file>: exclusive create (fails when it exists)"
#define PATH_TEMP_HELP "temp-path <dir> [prefix]: print a unique non-existing path"
#define PATH_REMOVE_FILE_HELP "remove-file <file>: delete one file"
#define PATH_REMOVE_DIR_HELP "remove-dir <dir>: delete one empty directory"
#define PATH_REMOVE_TREE_HELP "remove-tree <dir>: recursive delete (refuses root/dot, depth 128, no link follow)"
#define PATH_SET_READONLY_HELP "set-readonly <path> [1|0]: set/clear the readonly attribute"
#define PATH_SET_HIDDEN_HELP "set-hidden <path> [1|0]: set/clear the hidden attribute (Windows only)"
#define PATH_SET_TIMES_HELP "set-times <path> <mtime> [atime]: set unix timestamps"
#define PATH_SYMLINK_HELP "symlink <target> <link>: create a symbolic link"
#define PATH_RENAME_HELP "rename <from> <to> [--force]: rename/move (same volume)"
#define PATH_FIND_HELP "find <root> <pattern> [--ci]: recursive file match"
#define PATH_TREE_HELP "tree <root> [depth]: indented directory tree"
#define PATH_DU_HELP "du <root>: recursive total bytes and file count"
#define PATH_LIST_DETAIL_HELP "list-detail <dir>: <type> <size> <name> per entry"

#endif // PATH_ACTION_H
