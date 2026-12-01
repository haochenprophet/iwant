#ifndef URI_ACTION_I
#define URI_ACTION_I

// One definition only: uri.cpp is the single translation unit that includes
// this file.  The last row is the all-zero anchor and is counted by
// URI_ACTION_COUNT, matching the file package convention.
#include "uri_action.h"

Action uri_action[] = {
	{ (int)UriAtcionClass::parse,     (ACTION_T)UriAtcion::parse,     EatcionRelation::equal, nullptr, (char *)"parse",     (char *)URI_PARSE_HELP },
	{ (int)UriAtcionClass::parse,     (ACTION_T)UriAtcion::parse,     EatcionRelation::equal, nullptr, (char *)"show",      (char *)URI_PARSE_HELP },
	{ (int)UriAtcionClass::transform, (ACTION_T)UriAtcion::build,     EatcionRelation::equal, nullptr, (char *)"build",     (char *)URI_BUILD_HELP },
	{ (int)UriAtcionClass::transform, (ACTION_T)UriAtcion::resolve,   EatcionRelation::equal, nullptr, (char *)"resolve",   (char *)URI_RESOLVE_HELP },
	{ (int)UriAtcionClass::transform, (ACTION_T)UriAtcion::resolve,   EatcionRelation::equal, nullptr, (char *)"join",      (char *)URI_RESOLVE_HELP },
	{ (int)UriAtcionClass::transform, (ACTION_T)UriAtcion::normalize, EatcionRelation::equal, nullptr, (char *)"normalize", (char *)URI_NORMALIZE_HELP },
	{ (int)UriAtcionClass::transform, (ACTION_T)UriAtcion::normalize, EatcionRelation::equal, nullptr, (char *)"norm",      (char *)URI_NORMALIZE_HELP },
	{ (int)UriAtcionClass::transform, (ACTION_T)UriAtcion::encode,    EatcionRelation::equal, nullptr, (char *)"encode",    (char *)URI_ENCODE_HELP },
	{ (int)UriAtcionClass::transform, (ACTION_T)UriAtcion::encode,    EatcionRelation::equal, nullptr, (char *)"escape",    (char *)URI_ENCODE_HELP },
	{ (int)UriAtcionClass::transform, (ACTION_T)UriAtcion::decode,    EatcionRelation::equal, nullptr, (char *)"decode",    (char *)URI_DECODE_HELP },
	{ (int)UriAtcionClass::transform, (ACTION_T)UriAtcion::decode,    EatcionRelation::equal, nullptr, (char *)"unescape",  (char *)URI_DECODE_HELP },
	{ (int)UriAtcionClass::query,     (ACTION_T)UriAtcion::query,     EatcionRelation::equal, nullptr, (char *)"query",     (char *)URI_QUERY_HELP },
	{ (int)UriAtcionClass::query,     (ACTION_T)UriAtcion::valid,     EatcionRelation::equal, nullptr, (char *)"valid",     (char *)URI_VALID_HELP },
	{ (int)UriAtcionClass::query,     (ACTION_T)UriAtcion::help,      EatcionRelation::equal, nullptr, (char *)"help",      (char *)URI_HELP_HELP },
	{ (int)UriAtcionClass::query,     (ACTION_T)UriAtcion::help,      EatcionRelation::equal, nullptr, (char *)"--help",    (char *)URI_HELP_HELP },
	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define URI_ACTION_COUNT (sizeof(uri_action) / sizeof(Action))

#endif // URI_ACTION_I
