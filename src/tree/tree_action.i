#ifndef TREE_ACTION_I
#define TREE_ACTION_I

// Ctree action table.  One definition only: tree.cpp is the single translation
// unit that includes this file.  The last row is the all-zero anchor and is
// counted by TREE_ACTION_COUNT.
#include "tree_action.h"

Action tree_action[] = {
	{ (int)TreeAtcionClass::help, (ACTION_T)TreeAtcion::help,       EatcionRelation::equal, nullptr, (char *)"help",      (char *)TREE_HELP_HELP },
	{ (int)TreeAtcionClass::help, (ACTION_T)TreeAtcion::help,       EatcionRelation::equal, nullptr, (char *)"-h",        (char *)TREE_HELP_HELP },
	{ (int)TreeAtcionClass::help, (ACTION_T)TreeAtcion::help,       EatcionRelation::equal, nullptr, (char *)"--help",    (char *)TREE_HELP_HELP },
	{ (int)TreeAtcionClass::db, (ACTION_T)TreeAtcion::init,           EatcionRelation::equal, nullptr, (char *)"init",       (char *)TREE_INIT_HELP },
	{ (int)TreeAtcionClass::modify, (ACTION_T)TreeAtcion::add_root,   EatcionRelation::equal, nullptr, (char *)"add-root",   (char *)TREE_ADD_ROOT_HELP },
	{ (int)TreeAtcionClass::modify, (ACTION_T)TreeAtcion::add_child,  EatcionRelation::equal, nullptr, (char *)"add-child",  (char *)TREE_ADD_CHILD_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::get,          EatcionRelation::equal, nullptr, (char *)"get",        (char *)TREE_GET_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::get_payload,  EatcionRelation::equal, nullptr, (char *)"get-payload",(char *)TREE_GET_PAYLOAD_HELP },
	{ (int)TreeAtcionClass::modify, (ACTION_T)TreeAtcion::update,     EatcionRelation::equal, nullptr, (char *)"update",     (char *)TREE_UPDATE_HELP },
	{ (int)TreeAtcionClass::modify, (ACTION_T)TreeAtcion::set_value,  EatcionRelation::equal, nullptr, (char *)"set-value",  (char *)TREE_SET_VALUE_HELP },
	{ (int)TreeAtcionClass::modify, (ACTION_T)TreeAtcion::set_label,  EatcionRelation::equal, nullptr, (char *)"set-label",  (char *)TREE_SET_LABEL_HELP },
	{ (int)TreeAtcionClass::modify, (ACTION_T)TreeAtcion::set_payload,EatcionRelation::equal, nullptr, (char *)"set-payload",(char *)TREE_SET_PAYLOAD_HELP },
	{ (int)TreeAtcionClass::modify, (ACTION_T)TreeAtcion::clear_payload,EatcionRelation::equal, nullptr, (char *)"clear-payload",(char *)TREE_CLEAR_PAYLOAD_HELP },
	{ (int)TreeAtcionClass::modify, (ACTION_T)TreeAtcion::move,       EatcionRelation::equal, nullptr, (char *)"move",       (char *)TREE_MOVE_HELP },
	{ (int)TreeAtcionClass::modify, (ACTION_T)TreeAtcion::remove,     EatcionRelation::equal, nullptr, (char *)"remove",     (char *)TREE_REMOVE_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::roots,        EatcionRelation::equal, nullptr, (char *)"roots",      (char *)TREE_ROOTS_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::children,     EatcionRelation::equal, nullptr, (char *)"children",   (char *)TREE_CHILDREN_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::parent,       EatcionRelation::equal, nullptr, (char *)"parent",     (char *)TREE_PARENT_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::path,         EatcionRelation::equal, nullptr, (char *)"path",       (char *)TREE_PATH_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::depth,        EatcionRelation::equal, nullptr, (char *)"depth",      (char *)TREE_DEPTH_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::subtree,      EatcionRelation::equal, nullptr, (char *)"subtree",    (char *)TREE_SUBTREE_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::find_label,   EatcionRelation::equal, nullptr, (char *)"find-label", (char *)TREE_FIND_LABEL_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::find_value,   EatcionRelation::equal, nullptr, (char *)"find-value", (char *)TREE_FIND_VALUE_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::find_payload, EatcionRelation::equal, nullptr, (char *)"find-payload",(char *)TREE_FIND_PAYLOAD_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::count,        EatcionRelation::equal, nullptr, (char *)"count",      (char *)TREE_COUNT_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::validate,     EatcionRelation::equal, nullptr, (char *)"validate",   (char *)TREE_VALIDATE_HELP },
	{ (int)TreeAtcionClass::query, (ACTION_T)TreeAtcion::dump,         EatcionRelation::equal, nullptr, (char *)"dump",       (char *)TREE_DUMP_HELP },
	{ (int)TreeAtcionClass::file, (ACTION_T)TreeAtcion::export_,       EatcionRelation::equal, nullptr, (char *)"export",     (char *)TREE_EXPORT_HELP },
	{ (int)TreeAtcionClass::file, (ACTION_T)TreeAtcion::import,        EatcionRelation::equal, nullptr, (char *)"import",     (char *)TREE_IMPORT_HELP },
	{ (int)TreeAtcionClass::codec, (ACTION_T)TreeAtcion::to_codec,     EatcionRelation::equal, nullptr, (char *)"to-codec",   (char *)TREE_TO_CODEC_HELP },
	{ (int)TreeAtcionClass::codec, (ACTION_T)TreeAtcion::from_codec,   EatcionRelation::equal, nullptr, (char *)"from-codec", (char *)TREE_FROM_CODEC_HELP },
	{ (int)TreeAtcionClass::algo, (ACTION_T)TreeAtcion::lca,            EatcionRelation::equal, nullptr, (char *)"lca",        (char *)TREE_LCA_HELP },
	{ (int)TreeAtcionClass::algo, (ACTION_T)TreeAtcion::distance,       EatcionRelation::equal, nullptr, (char *)"distance",   (char *)TREE_DISTANCE_HELP },
	{ (int)TreeAtcionClass::algo, (ACTION_T)TreeAtcion::path_stats,     EatcionRelation::equal, nullptr, (char *)"path-stats", (char *)TREE_PATH_STATS_HELP },
	{ (int)TreeAtcionClass::algo, (ACTION_T)TreeAtcion::demo,           EatcionRelation::equal, nullptr, (char *)"demo",       (char *)TREE_DEMO_HELP },
	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define TREE_ACTION_COUNT (sizeof(tree_action) / sizeof(Action))

#endif // TREE_ACTION_I
