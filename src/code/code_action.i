#ifndef CODE_ACTION_I
#define CODE_ACTION_I

#include "code_action.h"

Action code_action[] = {
	{ (int)CodeAtcionClass::create,(ACTION_T)CodeAtcion::create_h , EatcionRelation::bit_and , nullptr ,(char *)"create_h",(char *)nullptr },
	{ (int)CodeAtcionClass::create,(ACTION_T)CodeAtcion::create_c , EatcionRelation::bit_and , nullptr ,(char *)"create_c",(char *)nullptr },
	{ (int)CodeAtcionClass::create,(ACTION_T)CodeAtcion::create_func , EatcionRelation::bit_and , nullptr ,(char *)"create_func",(char *)nullptr },

#define CODE_LANG_HELP "lang [knowledge.kdb]"
#define CODE_TOKENIZE_HELP "tokenize <source_file> [knowledge.kdb]"
#define CODE_PARSE_HELP "parse <source_file> [knowledge.kdb]"
#define CODE_STORE_HELP "store <knowledge.kdb> [export <out.kdb>]"
#define CODE_CHECK_HELP "check <source_file> [knowledge.kdb]"
#define CODE_IR_HELP "ir <source_file> [knowledge.kdb]"
#define CODE_GEN_HELP "gen <source_file> <knowledge.kdb> <cpp|py> [out_file] [style 0|1]"
#define CODE_VERIFY_HELP "verify <source_file> <knowledge.kdb> <cpp|py>"
#define CODE_DEBUG_HELP "debug <source_file> <knowledge.kdb> <cpp|py> [trace_file]"
#define CODE_SELFHOST_HELP "selfhost <words.kdb> <out_dir>"
#define CODE_REPAIR_HELP "repair <source_file> <knowledge.kdb> <cpp|py> [out_file]"
#define CODE_ACTIONGEN_HELP "actiongen <actions.kdb> <out_dir>"
#define CODE_SCAN_HELP "scan <dir> <cpp|py> [list_out]"
#define CODE_OPT_HELP "opt <source_file> <knowledge.kdb> [cpp|py] [out_file]"
#define CODE_TREE_HELP "tree <source_file> <knowledge.kdb> [language] [json_out]"
#define CODE_TREE_FIND_HELP "tree_find <source_file> <knowledge.kdb> <kind> [name]"
#define CODE_VCS_HELP "vcs init [dir] | hash-object [-w] <file> | cat-file -t|-p <sha> | rev-parse <rev> | status [--short]"

	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::lang , EatcionRelation::equal , nullptr ,(char *)"lang",(char *)CODE_LANG_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::tokenize , EatcionRelation::equal , nullptr ,(char *)"tokenize",(char *)CODE_TOKENIZE_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::parse , EatcionRelation::equal , nullptr ,(char *)"parse",(char *)CODE_PARSE_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::store , EatcionRelation::equal , nullptr ,(char *)"store",(char *)CODE_STORE_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::check , EatcionRelation::equal , nullptr ,(char *)"check",(char *)CODE_CHECK_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::ir , EatcionRelation::equal , nullptr ,(char *)"ir",(char *)CODE_IR_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::gen , EatcionRelation::equal , nullptr ,(char *)"gen",(char *)CODE_GEN_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::verify , EatcionRelation::equal , nullptr ,(char *)"verify",(char *)CODE_VERIFY_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::debug , EatcionRelation::equal , nullptr ,(char *)"debug",(char *)CODE_DEBUG_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::selfhost , EatcionRelation::equal , nullptr ,(char *)"selfhost",(char *)CODE_SELFHOST_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::repair , EatcionRelation::equal , nullptr ,(char *)"repair",(char *)CODE_REPAIR_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::actiongen , EatcionRelation::equal , nullptr ,(char *)"actiongen",(char *)CODE_ACTIONGEN_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::scan , EatcionRelation::equal , nullptr ,(char *)"scan",(char *)CODE_SCAN_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::opt , EatcionRelation::equal , nullptr ,(char *)"opt",(char *)CODE_OPT_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::tree , EatcionRelation::equal , nullptr ,(char *)"tree",(char *)CODE_TREE_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::tree_find , EatcionRelation::equal , nullptr ,(char *)"tree_find",(char *)CODE_TREE_FIND_HELP },
	{ (int)CodeAtcionClass::none,(ACTION_T)CodeAtcion::vcs , EatcionRelation::equal , nullptr ,(char *)"vcs",(char *)CODE_VCS_HELP },

	//end:0 is the table end anchor
	{ 0,0,EatcionRelation::none,nullptr,nullptr,nullptr },
};

#define  CODE_ACTION_COUNT (sizeof(code_action) / sizeof(Action))

#endif