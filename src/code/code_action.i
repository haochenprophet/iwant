#ifndef CODE_ACTION_I
#define CODE_ACTION_I

//Ccode action table.
//This file carries a definition, so exactly one translation unit (code.cpp)
//may include it. It holds rows only: the CODE_*_HELP strings live in
//code_action.h so every TU that includes that header can reuse them.
#include "code_action.h"

Action code_action[] = {
	//create: template generator bits, OR-ed by Ccode::create_cmd with set_package
	{ (int)CodeAtcionClass::create, (ACTION_T)CodeAtcion::create_h,    EatcionRelation::bit_and, nullptr, (char *)"create_h",    (char *)CODE_CREATE_H_HELP },
	{ (int)CodeAtcionClass::create, (ACTION_T)CodeAtcion::create_c,    EatcionRelation::bit_and, nullptr, (char *)"create_c",    (char *)CODE_CREATE_C_HELP },
	{ (int)CodeAtcionClass::create, (ACTION_T)CodeAtcion::create_func, EatcionRelation::bit_and, nullptr, (char *)"create_func", (char *)CODE_CREATE_FUNC_HELP },

	//intel: one row per CLI word, help text defined above
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::lang,        EatcionRelation::equal,   nullptr, (char *)"lang",        (char *)CODE_LANG_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::tokenize,    EatcionRelation::equal,   nullptr, (char *)"tokenize",    (char *)CODE_TOKENIZE_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::parse,       EatcionRelation::equal,   nullptr, (char *)"parse",       (char *)CODE_PARSE_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::store,       EatcionRelation::equal,   nullptr, (char *)"store",       (char *)CODE_STORE_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::check,       EatcionRelation::equal,   nullptr, (char *)"check",       (char *)CODE_CHECK_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::ir,          EatcionRelation::equal,   nullptr, (char *)"ir",          (char *)CODE_IR_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::gen,         EatcionRelation::equal,   nullptr, (char *)"gen",         (char *)CODE_GEN_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::verify,      EatcionRelation::equal,   nullptr, (char *)"verify",      (char *)CODE_VERIFY_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::debug,       EatcionRelation::equal,   nullptr, (char *)"debug",       (char *)CODE_DEBUG_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::selfhost,    EatcionRelation::equal,   nullptr, (char *)"selfhost",    (char *)CODE_SELFHOST_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::repair,      EatcionRelation::equal,   nullptr, (char *)"repair",      (char *)CODE_REPAIR_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::actiongen,   EatcionRelation::equal,   nullptr, (char *)"actiongen",   (char *)CODE_ACTIONGEN_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::scan,        EatcionRelation::equal,   nullptr, (char *)"scan",        (char *)CODE_SCAN_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::opt,         EatcionRelation::equal,   nullptr, (char *)"opt",         (char *)CODE_OPT_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::tree,        EatcionRelation::equal,   nullptr, (char *)"tree",        (char *)CODE_TREE_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::tree_find,   EatcionRelation::equal,   nullptr, (char *)"tree_find",   (char *)CODE_TREE_FIND_HELP },
	{ (int)CodeAtcionClass::none,   (ACTION_T)CodeAtcion::vcs,         EatcionRelation::equal,   nullptr, (char *)"vcs",         (char *)CODE_VCS_HELP },

	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define CODE_ACTION_COUNT (sizeof(code_action) / sizeof(Action))

#endif
