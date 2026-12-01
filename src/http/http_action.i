#ifndef HTTP_ACTION_I
#define HTTP_ACTION_I

#include "http_action.h"

Action http_action[] = {
	{ (int)HttpAtcionClass::request, (ACTION_T)HttpAtcion::get,     EatcionRelation::equal, nullptr, (char *)"get",     (char *)HTTP_GET_HELP },
	{ (int)HttpAtcionClass::request, (ACTION_T)HttpAtcion::get,     EatcionRelation::equal, nullptr, (char *)"fetch",   (char *)HTTP_GET_HELP },
	{ (int)HttpAtcionClass::request, (ACTION_T)HttpAtcion::head,    EatcionRelation::equal, nullptr, (char *)"head",    (char *)HTTP_HEAD_HELP },
	{ (int)HttpAtcionClass::request, (ACTION_T)HttpAtcion::post,    EatcionRelation::equal, nullptr, (char *)"post",    (char *)HTTP_POST_HELP },
	{ (int)HttpAtcionClass::request, (ACTION_T)HttpAtcion::put,     EatcionRelation::equal, nullptr, (char *)"put",     (char *)HTTP_PUT_HELP },
	{ (int)HttpAtcionClass::request, (ACTION_T)HttpAtcion::_delete, EatcionRelation::equal, nullptr, (char *)"delete",  (char *)HTTP_DELETE_HELP },
	{ (int)HttpAtcionClass::request, (ACTION_T)HttpAtcion::_delete, EatcionRelation::equal, nullptr, (char *)"del",     (char *)HTTP_DELETE_HELP },
	{ (int)HttpAtcionClass::request, (ACTION_T)HttpAtcion::request, EatcionRelation::equal, nullptr, (char *)"request", (char *)HTTP_REQUEST_HELP },
	{ (int)HttpAtcionClass::server,  (ACTION_T)HttpAtcion::serve,   EatcionRelation::equal, nullptr, (char *)"serve",   (char *)HTTP_SERVE_HELP },
	{ (int)HttpAtcionClass::parse,   (ACTION_T)HttpAtcion::parse,   EatcionRelation::equal, nullptr, (char *)"parse",   (char *)HTTP_PARSE_HELP },
	{ (int)HttpAtcionClass::parse,   (ACTION_T)HttpAtcion::help,    EatcionRelation::equal, nullptr, (char *)"help",    (char *)HTTP_HELP_HELP },
	{ (int)HttpAtcionClass::parse,   (ACTION_T)HttpAtcion::help,    EatcionRelation::equal, nullptr, (char *)"--help",  (char *)HTTP_HELP_HELP },
	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define HTTP_ACTION_COUNT (sizeof(http_action) / sizeof(Action))

#endif // HTTP_ACTION_I
