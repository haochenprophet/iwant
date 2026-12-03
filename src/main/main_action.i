#ifndef MAIN_ACTION_I
#define MAIN_ACTION_I

//Cmain action table: one row per CLI word.
//Layout rule: every #define stays above the array, the braces hold rows only.
#include "main_action.h"

Action main_action[] = {
	{ (int)MainAtcionClass::create, (ACTION_T)MainAtcion::create_main, EatcionRelation::bit_and, nullptr, (char *)"create_main", (char *)nullptr },

	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define MAIN_ACTION_COUNT (sizeof(main_action) / sizeof(Action))

#endif
