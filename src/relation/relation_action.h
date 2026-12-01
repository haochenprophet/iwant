#ifndef RELATION_ACTION_H
#define RELATION_ACTION_H
#include "bit/bits_def.h"
#include "action/action_type.h"

//Round 006: Crelation becomes a command object (L1.5 -> L2)
enum class RelationAtcionClass
{
	none,
	edit,
	query,
};

enum class RelationAtcion {
	none = 0,
	add = BIT0,
	list = BIT1,
	find = BIT2,
	clear = BIT3,
	help = BIT4,
	who = BIT5,
	sql = BIT6,
};

//CLI help text: defined here so relation_action.i and other TUs share one copy.
#define RELATION_ADD_HELP   "add <target> <type>   bind this object to a family member"
#define RELATION_LIST_HELP  "list                 list relations of this object"
#define RELATION_FIND_HELP  "find <type>          list relations of one type"
#define RELATION_CLEAR_HELP "clear                remove all relations"
#define RELATION_WHO_HELP   "who <target> [type]  reverse query: who points to target"
#define RELATION_SQL_HELP   "sql                  print INSERT statements for own relations"
#define RELATION_HELP_HELP  "help                 show this help"
#define RELATION_TYPES      "types: time human logic mathematics code positional"

#endif
