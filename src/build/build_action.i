#ifndef BUILD_ACTION_I
#define BUILD_ACTION_I

//Cbuild action table: rows only. The BUILD_*_HELP strings live in build_action.h.
//This file carries a definition: exactly one translation unit may include it.
#include "build_action.h"

Action build_action[] = {
	{ (int)CbuileAtcionClass::create, (ACTION_T)CbuileAtcion::create_all_h_inclued, EatcionRelation::equal, nullptr, (char *)"create_all_h", (char *)CREATE_ALL_H_INCLUDE_HELP },

	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define BUILD_ACTION_COUNT (sizeof(build_action) / sizeof(Action))

#endif
