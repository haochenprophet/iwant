#ifndef MY_SQL_ACTION_I
#define MY_SQL_ACTION_I

//Cmy_sql action table: rows only. The *_HELP strings live in my_sql_action.h.
//This file carries a definition: exactly one translation unit may include it.
#include "my_sql_action.h"

Action my_sql_action[] = {
	{ (int)MySqlActionClass::create, (ACTION_T)MySqlAtcion::create_db,   EatcionRelation::equal, nullptr, (char *)"create_db",   (char *)CREATE_DB_HELP },
	{ (int)MySqlActionClass::create, (ACTION_T)MySqlAtcion::create_tab,  EatcionRelation::equal, nullptr, (char *)"create_tab",  (char *)CREATE_TAB_HELP },
	{ (int)MySqlActionClass::drop,   (ACTION_T)MySqlAtcion::drop_db,     EatcionRelation::equal, nullptr, (char *)"drop_db",     (char *)DROP_DB_HELP },
	{ (int)MySqlActionClass::drop,   (ACTION_T)MySqlAtcion::drop_tab,    EatcionRelation::equal, nullptr, (char *)"drop_tab",    (char *)DROP_TAB_HELP },
	{ (int)MySqlActionClass::query,  (ACTION_T)MySqlAtcion::query,       EatcionRelation::equal, nullptr, (char *)"query",       (char *)QUERY_HELP },
	{ (int)MySqlActionClass::update, (ACTION_T)MySqlAtcion::verify_id,   EatcionRelation::equal, nullptr, (char *)"verify_id",   (char *)VERIFY_ID_HELP },
	{ (int)MySqlActionClass::alert,  (ACTION_T)MySqlAtcion::add_uuid,    EatcionRelation::equal, nullptr, (char *)"add_uuid",    (char *)ADD_UUID_HELP },
	{ (int)MySqlActionClass::alert,  (ACTION_T)MySqlAtcion::update_uuid, EatcionRelation::equal, nullptr, (char *)"update_uuid", (char *)UPDATE_UUID_HELP },
	{ (int)MySqlActionClass::query,  (ACTION_T)MySqlAtcion::show_db,     EatcionRelation::equal, nullptr, (char *)"show_db",     (char *)SHOW_DB_HELP },
	{ (int)MySqlActionClass::query,  (ACTION_T)MySqlAtcion::show_tab,    EatcionRelation::equal, nullptr, (char *)"show_tab",    (char *)SHOW_TAB_HELP },
	{ (int)MySqlActionClass::query,  (ACTION_T)MySqlAtcion::show_col,    EatcionRelation::equal, nullptr, (char *)"show_col",    (char *)SHOW_COL_HELP },
	{ (int)MySqlActionClass::query,  (ACTION_T)MySqlAtcion::is_exist,    EatcionRelation::equal, nullptr, (char *)"is_exist",     (char *)IS_EXIST_HELP },

	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define MY_SQL_ACTION_COUNT (sizeof(my_sql_action) / sizeof(Action))

#endif
