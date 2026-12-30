#ifndef TREE_ACTION_H
#define TREE_ACTION_H

#include "action/action_type.h"

// Ctree command bits.  Every value is a single BITn of ACTION_T; the table in
// tree_action.i is the single command surface of the tree package.
namespace n_tree {

	enum class TreeAtcionClass
	{
		none = 0,
		help = 1,
		db = 2,
		query = 3,
		modify = 4,
		file = 5,
		codec = 6,
		algo = 7,
	};

	enum class TreeAtcion : unsigned long long
	{
		none = 0,
		help = 1ull << 0,
		init = 1ull << 1,
		add_root = 1ull << 2,
		add_child = 1ull << 3,
		get = 1ull << 4,
		get_payload = 1ull << 5,
		update = 1ull << 6,
		set_value = 1ull << 7,
		set_label = 1ull << 8,
		set_payload = 1ull << 9,
		clear_payload = 1ull << 10,
		move = 1ull << 11,
		remove = 1ull << 12,
		roots = 1ull << 13,
		children = 1ull << 14,
		parent = 1ull << 15,
		path = 1ull << 16,
		depth = 1ull << 17,
		subtree = 1ull << 18,
		find_label = 1ull << 19,
		find_value = 1ull << 20,
		find_payload = 1ull << 21,
		count = 1ull << 22,
		validate = 1ull << 23,
		dump = 1ull << 24,
		export_ = 1ull << 25,
		import = 1ull << 26,
		to_codec = 1ull << 27,
		from_codec = 1ull << 28,
		lca = 1ull << 29,
		distance = 1ull << 30,
		path_stats = 1ull << 31,
		demo = 1ull << 32,
	};


}

#define TREE_HELP_HELP "help: show this action list and usage"
#define TREE_INIT_HELP "init: start from an empty database (saves an empty --file when given)"
#define TREE_ADD_ROOT_HELP "add-root <value> [label] [type] [property]: add a root, print its id"
#define TREE_ADD_CHILD_HELP "add-child <parent> <value> [label] [type] [property]: add a child, print its id"
#define TREE_GET_HELP "get <id>: print id/parent/value/type/property/label(hex)"
#define TREE_GET_PAYLOAD_HELP "get-payload <id>: print id/payload tag/text token"
#define TREE_UPDATE_HELP "update <id> <value> [label] [type] [property]: replace node fields"
#define TREE_SET_VALUE_HELP "set-value <id> <value>: set one node value"
#define TREE_SET_LABEL_HELP "set-label <id> <label>: set one node label"
#define TREE_SET_PAYLOAD_HELP "set-payload <id> <tag> <text>: set payload token (builtin point custom)"
#define TREE_CLEAR_PAYLOAD_HELP "clear-payload <id>: clear one node payload"
#define TREE_MOVE_HELP "move <id> <new_parent>: reparent (<new_parent> 0 = root), rejects cycles"
#define TREE_REMOVE_HELP "remove <id> [--recursive]: remove a leaf or (with --recursive) a subtree"
#define TREE_ROOTS_HELP "roots: print root ids in order"
#define TREE_CHILDREN_HELP "children <id>: print child ids in order"
#define TREE_PARENT_HELP "parent <id>: print parent id (0 for root)"
#define TREE_PATH_HELP "path <id>: print root-to-node ids"
#define TREE_DEPTH_HELP "depth <id>: print root depth (root=0)"
#define TREE_SUBTREE_HELP "subtree <id>: print preorder subtree ids"
#define TREE_FIND_LABEL_HELP "find-label <label>: print ids with this label (ascending)"
#define TREE_FIND_VALUE_HELP "find-value <value>: print ids with this value (ascending)"
#define TREE_FIND_PAYLOAD_HELP "find-payload <tag> <text>: print ids whose payload equals token (ascending)"
#define TREE_COUNT_HELP "count: print nodes=<n> roots=<r>"
#define TREE_VALIDATE_HELP "validate: check store invariants (ok or error)"
#define TREE_DUMP_HELP "dump: print tree-db/1, or tree-db/2 when payloads are present"
#define TREE_EXPORT_HELP "export <path>: write tree-db/1 or tree-db/2 (payloads) atomically"
#define TREE_IMPORT_HELP "import <path>: replace from a tree-db/1 or tree-db/2 file (atomic)"
#define TREE_TO_CODEC_HELP "to-codec <path>: write tree-codec/1 (legacy) or tree-codec/2 (payloads) atomically"
#define TREE_FROM_CODEC_HELP "from-codec <path>: replace from a tree-codec/1 or tree-codec/2 file"
#define TREE_LCA_HELP "lca <a> <b>: lowest common ancestor id via Ctree_lca (same tree)"
#define TREE_DISTANCE_HELP "distance <a> <b>: edge distance between two nodes (same tree)"
#define TREE_PATH_STATS_HELP "path-stats <a> <b>: print sum=<s> min=<m> max=<x> along the path via Ctree_hld"
#define TREE_DEMO_HELP "demo: run a self-contained deterministic showcase of all tree structures"

#endif // TREE_ACTION_H
