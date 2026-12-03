#ifndef BUILD_ACTION_H
#define BUILD_ACTION_H
#include "bit/bits_def.h"
#include "action/action_type.h"

enum class CbuileAtcionClass
{
	none,
	create,
};

enum class CbuileAtcion {
	create_all_h_inclued,
};

//CLI help text: defined here so build_action.i and other TUs share one copy.
#define BUILD_MAIN_HELP "build  [cmd]"
#define CREATE_ALL_H_INCLUDE_HELP "cmd:create_all_h"

#endif
