#ifndef KEYWORDS_ACTION_I
#define KEYWORDS_ACTION_I

//Ckeywords action table: rows only. The KEYWORDS_*_HELP strings live in keywords_action.h.
//This file carries a definition: exactly one translation unit may include it.
#include "keywords_action.h"

Action keywords_action[] = {
	{ (int)KeywordsAtcionClass::run,  (ACTION_T)KeywordsAtcion::run,       EatcionRelation::equal, nullptr, (char *)"run",    (char *)KEYWORDS_RUN_HELP },
	{ (int)KeywordsAtcionClass::run,  (ACTION_T)KeywordsAtcion::eval,      EatcionRelation::equal, nullptr, (char *)"eval",   (char *)KEYWORDS_EVAL_HELP },
	{ (int)KeywordsAtcionClass::run,  (ACTION_T)KeywordsAtcion::trace_run, EatcionRelation::equal, nullptr, (char *)"trace",  (char *)KEYWORDS_TRACE_HELP },
	{ (int)KeywordsAtcionClass::none, (ACTION_T)KeywordsAtcion::status,    EatcionRelation::equal, nullptr, (char *)"status", (char *)KEYWORDS_STATUS_HELP },

	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define KEYWORDS_ACTION_COUNT (sizeof(keywords_action) / sizeof(Action))

#endif
