#ifndef FILE_ACTION_H
#define FILE_ACTION_H
#include "bit/bits_def.h"
#include "action/action_type.h"

enum class FileAtcionClass
{
	none,
	create,
	remove,
	rename,
	read,
	write,
	rd_wr,//read and write
	exist,
	size,
	merge,
	replace,
	compare,
	insert,
	checksum,
	crc,
	md5,  
	find,
	list,
	diff,
	swap,
};

enum class FileAtcion {
	none,//for 0 action
	read,
	cat,
	cut,
	copy,
	cp,
	create,
	add,
	remove,
	rm,
	_delete,
	del,
	rename,
	rn,
	move,
	mv,
	exist,
	ex,
	size,
	sz,
	merge,
	merge_op,//operator +
	replace,
	rp,
	compare,
	fc,
	insert,
	ins,
	checksum,
	chksum,
	crc,
	md5,
	find,
	fd,
	find_replace,
	fr,
	list,
	ls,
	dir,
	ll,
	different,
	diff,
	swap,
	sw,
	//file capability map: meta,text,dir,hash,path
	write,
	append,
	truncate,
	touch,
	stat,
	type,
	times,
	chmod,
	head,
	tail,
	wc,
	od,
	grep,
	mkdir,
	rmdir,
	walk,
	tree,
	glob,
	sha256,
	verify,
	cmp,
	realpath,
	normalize,
	basename,
	dirname,
	ext,
	join,
	temp,
	du,
	//file tree subsystem (O1 file-tree campaign)
	ftree
};

//CLI help text: defined here so file_action.i and other TUs share one copy.
#define FILE_READ_HELP "read <FileName>"
#define FILE_CAT_HELP  "cat  <FileName> [start] [size] [DisplayType={string,hex,hex_offset}]"
#define FILE_CUT_HELP  "cut  <FileName> [start] [size] [outfilename]"
#define FILE_COPY_HELP "copy <FileName> [outfilename]"
#define FILE_CP_HELP   "cp   <FileName> [outfilename]"

#define FILE_CREATE_HELP "create <FileName>"
#define FILE_ADD_HELP   "add   <FileName>"
//remove
#define FILE_REMOVE_HELP "remove <FileName>"
#define FILE_RM_HELP   "rm   <FileName>"
#define FILE_DELETE_HELP "delete <FileName>"
#define FILE_DEL_HELP   "del   <FileName>"
//rename
#define FILE_RENAME_HELP "rename <OldFileName> [NewFileName]"
#define FILE_RN_HELP   "rn   <OldFileName> [NewFileName]"
#define FILE_MOVE_HELP   "move   <OldFileName> [NewFileName]"
#define FILE_MV_HELP   "mv   <OldFileName> [NewFileName]"
//exist
#define FILE_EXIST_HELP "exist <FileName>"
#define FILE_EX_HELP   "ex   <FileName>"
//size
#define FILE_SIZE_HELP "size <FileName>"
#define FILE_SZ_HELP   "sz   <FileName>"
//add
#define FILE_MERGE_HELP "merge file[1] ... file[n] OutputFilename"
#define FILE_MERGE_OP_HELP "+ file[1] ... file[n] OutputFilename"
//replace
#define FILE_REPLACE_HELP   "replace   <InFileName> <OutFileName> <find> <replace> <type=S:string or F:file> [end_find] [1/0 1:replace_end 0:no replace]"
#define FILE_RP_HELP        "rp   <InFileName> <OutFileName> <find> <replace> <type=S:string or F:file or L:line> [end_find] [1/0 1:replace_end 0:no replace]"
//compare
#define FILE_COMPARE_HELP   "compare   <FileName1> <FileName2>"
#define FILE_FC_HELP        "fc  <FileName1> <FileName2>"
//insert //argv[1]=<input_file> argv[2]=<output_file> argv[3]=<instert_data> argv[4]<data_type:F:file S:string>  argv[5]=<offset/linue_number/find_data>  argv[6]<L:linue_number O:insert_offset B:find_data Before A:find_data after>
#define FILE_INSERT_HELP   "insert   <input_file> <output_file> <instert_data> <data_type:F:file S:string> <offset/linue_number/find_data> <L:linue_number O:insert_offset B:find_data Before A:find_data after>"
#define FILE_INS_HELP       "ins  <input_file> <output_file> <instert_data> <data_type:F:file S:string> <offset/linue_number/find_data> <L:linue_number O:insert_offset B:find_data Before A:find_data after>"
//checksum
#define FILE_CHECKSUM_HELP   "checksum   <FileName>"
#define FILE_CHKSUM_HELP     "chksum  <FileName>"
//crc
#define FILE_CRC_HELP   "crc   <FileName> [math]"
//md5
#define FILE_MD5_HELP   "md5   <FileName> [before_print] [after_print]"
//find
#define FILE_FIND_HELP   "find <dir> <term>"
#define FILE_FD_HELP   "fd <dir> <term>"
//find and relpace
#define FILE_FIND_RELPACE_HELP   "find_relpace <dir> <term> <find_string> <target_strring>"
#define FILE_FR_HELP   "fr <dir> <term> <find_string> <target_strring>"
//list ,ll ,ls,dir
#define FILE_LIST_HELP   "list <dir> <term>"
#define FILE_DIR_HELP    "dir <dir> <term>"
#define FILE_LS_HELP    "ls <dir> <term>"
#define FILE_LL_HELP    "ll <dir> <term>"

//different
#define FILE_DIFFERENT_HELP   "different   <FileName1> <FileName2>"
#define FILE_DIFF_HELP        "diff  <FileName1> <FileName2>"

//char* source_file, char* target_file, long start = 0, long size = -1, char* out_file = (char*)"out"
#define FILE_SWAP_HELP   "swap   <source_file> <target_file> <start_offset> <size> [out_file]"
#define FILE_SW_HELP     "sw     <source_file> <target_file> <start_offset> <size> [out_file]"

//write ,append ,truncate ,touch
#define FILE_WRITE_HELP     "write <FileName> <Text>"
#define FILE_APPEND_HELP    "append <FileName> <Text>"
#define FILE_TRUNCATE_HELP  "truncate <FileName> <Size>"
#define FILE_TOUCH_HELP     "touch <FileName>"
//meta
#define FILE_STAT_HELP      "stat <Path>"
#define FILE_TYPE_HELP      "type <Path>"
#define FILE_TIMES_HELP     "times <Path> [UnixTime]"
#define FILE_CHMOD_HELP     "chmod <Path> <Mode>"
//text
#define FILE_HEAD_HELP      "head <FileName> [Lines]"
#define FILE_TAIL_HELP      "tail <FileName> [Lines]"
#define FILE_WC_HELP        "wc <FileName>"
#define FILE_OD_HELP        "od <FileName> [Offset] [Length]"
#define FILE_GREP_HELP      "grep <FileName> <Pattern>"
//dir
#define FILE_MKDIR_HELP     "mkdir <DirName> [-p]"
#define FILE_RMDIR_HELP     "rmdir <DirName>"
#define FILE_WALK_HELP      "walk <DirName>"
#define FILE_TREE_HELP      "tree <DirName> [--depth N] [--follow] [--no-hidden] [--attrs] [--json] [--sort name|size|mtime|none] [--limit N]"
#define FILE_GLOB_HELP      "glob <DirName> <Pattern>"
//hash
#define FILE_SHA256_HELP    "sha256 <FileName>"
#define FILE_VERIFY_HELP    "verify <FileName> <Hex>"
#define FILE_CMP_HELP       "cmp <FileName1> <FileName2>"
//path
#define FILE_REALPATH_HELP  "realpath <Path>"
#define FILE_NORMALIZE_HELP "normalize <Path>"
#define FILE_BASENAME_HELP  "basename <Path>"
#define FILE_DIRNAME_HELP   "dirname <Path>"
#define FILE_EXT_HELP       "ext <Path>"
#define FILE_JOIN_HELP      "join <DirName> <Name>"
#define FILE_TEMP_HELP      "temp <Path>"
#define FILE_DU_HELP        "du <DirName>"
//file tree subsystem
#define FILE_FTREE_HELP     "ftree <command> <dir> [args] [options]  (tree|stat|find|lca|hash|check|mkdir|touch|remove|rename|chmod|times; see --help)"

#endif
