#ifndef RELATION_ACTION_I
#define RELATION_ACTION_I

//Crelation action table: rows only. The RELATION_*_HELP strings live in relation_action.h.
//This file carries a definition: exactly one translation unit may include it.
#include "relation_action.h"

Action relation_action[] = {
	{ (int)RelationAtcionClass::edit,  (ACTION_T)RelationAtcion::add,   EatcionRelation::equal, nullptr, (char *)"add",   (char *)RELATION_ADD_HELP },
	{ (int)RelationAtcionClass::query, (ACTION_T)RelationAtcion::list,  EatcionRelation::equal, nullptr, (char *)"list",  (char *)RELATION_LIST_HELP },
	{ (int)RelationAtcionClass::query, (ACTION_T)RelationAtcion::find,  EatcionRelation::equal, nullptr, (char *)"find",  (char *)RELATION_FIND_HELP },
	{ (int)RelationAtcionClass::edit,  (ACTION_T)RelationAtcion::clear, EatcionRelation::equal, nullptr, (char *)"clear", (char *)RELATION_CLEAR_HELP },
	{ (int)RelationAtcionClass::query, (ACTION_T)RelationAtcion::who,   EatcionRelation::equal, nullptr, (char *)"who",   (char *)RELATION_WHO_HELP },
	{ (int)RelationAtcionClass::query, (ACTION_T)RelationAtcion::sql,   EatcionRelation::equal, nullptr, (char *)"sql",   (char *)RELATION_SQL_HELP },
	{ (int)RelationAtcionClass::query, (ACTION_T)RelationAtcion::help,  EatcionRelation::equal, nullptr, (char *)"help",  (char *)RELATION_HELP_HELP },

	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define RELATION_ACTION_COUNT (sizeof(relation_action) / sizeof(Action))

#endif
