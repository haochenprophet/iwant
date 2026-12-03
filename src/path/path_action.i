#ifndef PATH_ACTION_I
#define PATH_ACTION_I

// Cpath action table.  One definition only: path.cpp is the single translation
// unit that includes this file.  The last row is the all-zero anchor and is
// counted by PATH_ACTION_COUNT.
#include "path_action.h"

Action path_action[] = {
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::detect,     EatcionRelation::equal, nullptr, (char *)"detect",     (char *)PATH_DETECT_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::is_abs,     EatcionRelation::equal, nullptr, (char *)"is-abs",     (char *)PATH_IS_ABS_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::is_abs,     EatcionRelation::equal, nullptr, (char *)"is-absolute",(char *)PATH_IS_ABS_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::is_rel,     EatcionRelation::equal, nullptr, (char *)"is-rel",     (char *)PATH_IS_REL_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::is_url,     EatcionRelation::equal, nullptr, (char *)"is-url",     (char *)PATH_IS_URL_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::root,       EatcionRelation::equal, nullptr, (char *)"root",       (char *)PATH_ROOT_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::split,      EatcionRelation::equal, nullptr, (char *)"split",      (char *)PATH_SPLIT_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::components, EatcionRelation::equal, nullptr, (char *)"components", (char *)PATH_COMPONENTS_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::dirname,    EatcionRelation::equal, nullptr, (char *)"dirname",    (char *)PATH_DIRNAME_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::basename,   EatcionRelation::equal, nullptr, (char *)"basename",   (char *)PATH_BASENAME_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::ext,        EatcionRelation::equal, nullptr, (char *)"ext",        (char *)PATH_EXT_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::stem,       EatcionRelation::equal, nullptr, (char *)"stem",       (char *)PATH_STEM_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::parent,     EatcionRelation::equal, nullptr, (char *)"parent",     (char *)PATH_PARENT_HELP },
	{ (int)PathAtcionClass::parse, (ACTION_T)PathAtcion::ancestors,  EatcionRelation::equal, nullptr, (char *)"ancestors",  (char *)PATH_ANCESTORS_HELP },
	{ (int)PathAtcionClass::transform, (ACTION_T)PathAtcion::normalize, EatcionRelation::equal, nullptr, (char *)"normalize", (char *)PATH_NORMALIZE_HELP },
	{ (int)PathAtcionClass::transform, (ACTION_T)PathAtcion::normalize, EatcionRelation::equal, nullptr, (char *)"norm",       (char *)PATH_NORMALIZE_HELP },
	{ (int)PathAtcionClass::transform, (ACTION_T)PathAtcion::join,      EatcionRelation::equal, nullptr, (char *)"join",       (char *)PATH_JOIN_HELP },
	{ (int)PathAtcionClass::transform, (ACTION_T)PathAtcion::relpath,   EatcionRelation::equal, nullptr, (char *)"relpath",    (char *)PATH_RELPATH_HELP },
	{ (int)PathAtcionClass::transform, (ACTION_T)PathAtcion::equal,     EatcionRelation::equal, nullptr, (char *)"equal",      (char *)PATH_EQUAL_HELP },
	{ (int)PathAtcionClass::url, (ACTION_T)PathAtcion::urlparse,   EatcionRelation::equal, nullptr, (char *)"url-parse",   (char *)PATH_URLPARSE_HELP },
	{ (int)PathAtcionClass::url, (ACTION_T)PathAtcion::urlparse,   EatcionRelation::equal, nullptr, (char *)"urlparse",    (char *)PATH_URLPARSE_HELP },
	{ (int)PathAtcionClass::url, (ACTION_T)PathAtcion::url_to_path, EatcionRelation::equal, nullptr, (char *)"url-to-path", (char *)PATH_URL_TO_PATH_HELP },
	{ (int)PathAtcionClass::url, (ACTION_T)PathAtcion::path_to_url, EatcionRelation::equal, nullptr, (char *)"path-to-url", (char *)PATH_PATH_TO_URL_HELP },
	{ (int)PathAtcionClass::url, (ACTION_T)PathAtcion::resolve,    EatcionRelation::equal, nullptr, (char *)"resolve",     (char *)PATH_RESOLVE_HELP },
	{ (int)PathAtcionClass::url, (ACTION_T)PathAtcion::ftp_norm,   EatcionRelation::equal, nullptr, (char *)"ftp-norm",    (char *)PATH_FTP_NORM_HELP },
	{ (int)PathAtcionClass::url, (ACTION_T)PathAtcion::ftp_parent, EatcionRelation::equal, nullptr, (char *)"ftp-parent",  (char *)PATH_FTP_PARENT_HELP },
	{ (int)PathAtcionClass::url, (ACTION_T)PathAtcion::http_norm,  EatcionRelation::equal, nullptr, (char *)"http-norm",   (char *)PATH_HTTP_NORM_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::absolute,  EatcionRelation::equal, nullptr, (char *)"absolute",  (char *)PATH_ABSOLUTE_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::absolute,  EatcionRelation::equal, nullptr, (char *)"abs",       (char *)PATH_ABSOLUTE_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::canonical, EatcionRelation::equal, nullptr, (char *)"canonical", (char *)PATH_CANONICAL_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::canonical, EatcionRelation::equal, nullptr, (char *)"realpath",  (char *)PATH_CANONICAL_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::expand,    EatcionRelation::equal, nullptr, (char *)"expand",    (char *)PATH_EXPAND_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::exists,    EatcionRelation::equal, nullptr, (char *)"exists",    (char *)PATH_EXISTS_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::isfile,    EatcionRelation::equal, nullptr, (char *)"is-file",   (char *)PATH_ISFILE_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::isfile,    EatcionRelation::equal, nullptr, (char *)"isfile",    (char *)PATH_ISFILE_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::isdir,     EatcionRelation::equal, nullptr, (char *)"is-dir",    (char *)PATH_ISDIR_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::isdir,     EatcionRelation::equal, nullptr, (char *)"isdir",     (char *)PATH_ISDIR_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::within,    EatcionRelation::equal, nullptr, (char *)"within",    (char *)PATH_WITHIN_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::same,      EatcionRelation::equal, nullptr, (char *)"same",      (char *)PATH_SAME_HELP },
	{ (int)PathAtcionClass::match, (ACTION_T)PathAtcion::match,    EatcionRelation::equal, nullptr, (char *)"match",      (char *)PATH_MATCH_HELP },
	{ (int)PathAtcionClass::match, (ACTION_T)PathAtcion::match,    EatcionRelation::equal, nullptr, (char *)"match-path", (char *)PATH_MATCH_PATH_HELP },
	{ (int)PathAtcionClass::match, (ACTION_T)PathAtcion::hasext,   EatcionRelation::equal, nullptr, (char *)"has-ext",    (char *)PATH_HASEXT_HELP },
	{ (int)PathAtcionClass::list, (ACTION_T)PathAtcion::list, EatcionRelation::equal, nullptr, (char *)"list", (char *)PATH_LIST_HELP },
	{ (int)PathAtcionClass::create, (ACTION_T)PathAtcion::mkdir,        EatcionRelation::equal, nullptr, (char *)"mkdir",        (char *)PATH_MKDIR_HELP },
	{ (int)PathAtcionClass::create, (ACTION_T)PathAtcion::mkdirs,       EatcionRelation::equal, nullptr, (char *)"mkdirs",       (char *)PATH_MKDIRS_HELP },
	{ (int)PathAtcionClass::create, (ACTION_T)PathAtcion::touch,        EatcionRelation::equal, nullptr, (char *)"touch",        (char *)PATH_TOUCH_HELP },
	{ (int)PathAtcionClass::create, (ACTION_T)PathAtcion::create_empty, EatcionRelation::equal, nullptr, (char *)"create-empty", (char *)PATH_CREATE_EMPTY_HELP },
	{ (int)PathAtcionClass::create, (ACTION_T)PathAtcion::temp_path,    EatcionRelation::equal, nullptr, (char *)"temp-path",    (char *)PATH_TEMP_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::stat,      EatcionRelation::equal, nullptr, (char *)"stat",      (char *)PATH_STAT_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::size,      EatcionRelation::equal, nullptr, (char *)"size",      (char *)PATH_SIZE_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::mtime,     EatcionRelation::equal, nullptr, (char *)"mtime",     (char *)PATH_MTIME_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::atime,     EatcionRelation::equal, nullptr, (char *)"atime",     (char *)PATH_ATIME_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::type,      EatcionRelation::equal, nullptr, (char *)"type",      (char *)PATH_TYPE_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::attrs,     EatcionRelation::equal, nullptr, (char *)"attrs",     (char *)PATH_ATTRS_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::show,      EatcionRelation::equal, nullptr, (char *)"show",      (char *)PATH_SHOW_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::volume,    EatcionRelation::equal, nullptr, (char *)"volume",    (char *)PATH_VOLUME_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::disk_free, EatcionRelation::equal, nullptr, (char *)"disk-free", (char *)PATH_DISK_FREE_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::is_link,   EatcionRelation::equal, nullptr, (char *)"is-link",   (char *)PATH_IS_LINK_HELP },
	{ (int)PathAtcionClass::fs, (ACTION_T)PathAtcion::readlink,  EatcionRelation::equal, nullptr, (char *)"readlink",  (char *)PATH_READLINK_HELP },
	{ (int)PathAtcionClass::help, (ACTION_T)PathAtcion::help, EatcionRelation::equal, nullptr, (char *)"help", (char *)PATH_HELP_HELP },
	{ (int)PathAtcionClass::help, (ACTION_T)PathAtcion::help, EatcionRelation::equal, nullptr, (char *)"-h",   (char *)PATH_HELP_HELP },
	{ (int)PathAtcionClass::help, (ACTION_T)PathAtcion::help, EatcionRelation::equal, nullptr, (char *)"--help", (char *)PATH_HELP_HELP },
	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define PATH_ACTION_COUNT (sizeof(path_action) / sizeof(Action))

#endif // PATH_ACTION_I
