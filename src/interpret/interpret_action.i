#ifndef INTERPRET_ACTION_I
#define INTERPRET_ACTION_I

#include "interpret_action.h"

#define INTERPRET_RUN_HELP "run <source> [knowledge.kdb] [--lang cpp|py] [--trace]"
#define INTERPRET_EVAL_HELP "eval \"<source text>\" [--lang cpp|py] [knowledge.kdb]"
#define INTERPRET_TRACE_HELP "trace <source> [knowledge.kdb] [--lang cpp|py]"
#define INTERPRET_STATUS_HELP "status"

Action interpret_action[] = {
	{ (int)InterpretAtcionClass::run, (ACTION_T)InterpretAtcion::run, EatcionRelation::equal, nullptr, (char *)"run", (char *)INTERPRET_RUN_HELP },
	{ (int)InterpretAtcionClass::run, (ACTION_T)InterpretAtcion::eval, EatcionRelation::equal, nullptr, (char *)"eval", (char *)INTERPRET_EVAL_HELP },
	{ (int)InterpretAtcionClass::run, (ACTION_T)InterpretAtcion::trace_run, EatcionRelation::equal, nullptr, (char *)"trace", (char *)INTERPRET_TRACE_HELP },
	{ (int)InterpretAtcionClass::none, (ACTION_T)InterpretAtcion::status, EatcionRelation::equal, nullptr, (char *)"status", (char *)INTERPRET_STATUS_HELP },

	//end:0 is the table end anchor
	{ 0,0,EatcionRelation::none,nullptr,nullptr,nullptr },
};

#define INTERPRET_ACTION_COUNT (sizeof(interpret_action) / sizeof(Action))

#endif
