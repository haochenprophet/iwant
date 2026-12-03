#ifndef CODE_ACTION_H
#define CODE_ACTION_H

#include "bit/bits_def.h"
#include "action/action_type.h"

enum class CodeAtcionClass
{
	none,
	create,
};

enum class CodeAtcion {
	create_h = BIT0,
	create_c = BIT1,
	create_func = BIT2,
	set_package = BIT3,
	lang = BIT4,
	tokenize = BIT5,
	parse = BIT6,
	store = BIT7,
	check = BIT8,
	ir = BIT9,
	gen = BIT10,
	verify = BIT11,
	debug = BIT12,
	selfhost = BIT13,
	repair = BIT14,
	actiongen = BIT15,
	scan = BIT16,
	opt = BIT17,
	tree = BIT18,
	tree_find = BIT19,
	vcs = BIT20,
};

#include "object/object.h"

namespace n_code_action {
	class Ccode_action :public Object
	{
	public:
		Ccode_action();
		~Ccode_action();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ccode_action); }
	};
}

//CLI help text: defined here so code_action.i and other TUs share one copy.
//create: template generator bits, OR-ed by Ccode::create_cmd with set_package
#define CODE_CREATE_H_HELP    "create_h <src_path> [pack]"
#define CODE_CREATE_C_HELP    "create_c <src_path> [pack]"
#define CODE_CREATE_FUNC_HELP "create_func <src_path> [pack]"
//intel pipeline: source file -> knowledge.kdb -> generated code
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

using namespace n_code_action;

#endif
