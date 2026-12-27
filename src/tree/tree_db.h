#ifndef TREE_DB_H
#define TREE_DB_H

#include "object/object.h"

#include <map>
#include <string>
#include <vector>

namespace n_tree_db {

	// One node record returned by Ctree_db::get_node.
	struct Ctree_db_node
	{
		long long id;
		long long parent;//0 for roots
		long long value;
		int type;
		int property;
		std::string label;
		Ctree_db_node();
	};

	// Generic persistent tree store: ordered forest of nodes with unique positive
	// 64-bit ids, parent links (0 = root), value, label (arbitrary bytes), type,
	// property, sibling order (children appended at the end), and label/value
	// secondary indexes. Nodes are inserted with auto-increment ids; the store
	// supports get/update/remove (leaf or whole subtree), move (cycle-checked),
	// roots/children/path/depth/subtree/is_ancestor queries and index lookups.
	//
	// Persistence uses the strict text format `tree-db/1`:
	//   tree-db/1
	//   count <n>
	//   node <id> <parent> <value> <type> <property> <label_hex_or_->
	// Nodes are written in preorder across roots (roots order, children order);
	// parent is 0 for roots and ids must appear before their children. Labels are
	// lowercase hex bytes ("-" for empty). decode/load are atomic: on failure the
	// current store is left unchanged and *err receives a short reason.
	// Limits: 1,000,000 nodes, 1 MiB labels, id <= LLONG_MAX-1.
	class Ctree_db :public Object
	{
	public:
		Ctree_db();
		Ctree_db(const Ctree_db &other);
		Ctree_db &operator = (const Ctree_db &other);
		~Ctree_db();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ctree_db); }

		static const char *format();

		// Insert a node; parent=0 adds a root, otherwise parent must exist.
		// Returns the new positive id, or -1 on invalid parent/label/limit.
		long long add_node(long long parent, long long value = 0,
			const std::string &label = "", int type = 0, int property = 0);
		long long add_root(long long value = 0, const std::string &label = "",
			int type = 0, int property = 0);
		long long add_child(long long parent, long long value = 0,
			const std::string &label = "", int type = 0, int property = 0);

		bool contains(long long id) const;
		size_t size() const;
		size_t root_count() const;
		bool empty() const;
		long long next_id() const;
		void clear();

		bool get_node(long long id, Ctree_db_node &out) const;
		bool update_node(long long id, long long value, const std::string &label,
			int type, int property);
		bool set_value(long long id, long long value);
		bool set_label(long long id, const std::string &label);

		// Remove a leaf (recursive=false fails when the node has children) or a
		// whole subtree (recursive=true). Unknown ids return false.
		bool remove_node(long long id, bool recursive = false);
		// Reparent id under new_parent (0 = make root); rejects cycles and unknown
		// ids. Sibling order: appended at the end of the new parent's children.
		bool move_node(long long id, long long new_parent);

		long long parent_of(long long id) const;//-1 unknown, 0 root, >0 parent
		size_t child_count(long long id) const;//0 unknown/leaf
		bool children(long long id, std::vector<long long> &out) const;
		bool roots(std::vector<long long> &out) const;
		// Root-to-id path / preorder subtree ids; out cleared first; false unknown.
		bool path(long long id, std::vector<long long> &out) const;
		bool subtree(long long id, std::vector<long long> &out) const;
		int depth(long long id) const;//-1 unknown, root=0
		bool is_ancestor(long long ancestor, long long node) const;
		// Secondary index lookups (out cleared first, ids ascending). Returns count.
		size_t find_label(const std::string &label, std::vector<long long> &out) const;
		size_t find_value(long long value, std::vector<long long> &out) const;

		// Structural/index consistency check; writes *err (if non-null) on failure.
		bool validate(std::string *err = nullptr) const;

		// Text serialization / deserialization (`tree-db/1`). deserialize is
		// atomic (old state kept on failure); max_nodes defaults to 1,000,000.
		bool serialize(std::string &out) const;
		bool deserialize(const std::string &text, std::string *err = nullptr,
			size_t max_nodes = 1000000);
		// File persistence: save atomically via a same-directory temp file +
		// rename (checked write/flush/fsync); load reads the whole file (cap
		// 256 MiB) then deserializes atomically. Errors set *err and return false.
		bool save_file(const std::string &path, std::string *err = nullptr) const;
		bool load_file(const std::string &path, std::string *err = nullptr);
	private:
		struct Node
		{
			long long id;
			long long parent;
			long long value;
			int type;
			int property;
			std::string label;
			std::vector<long long> children;
			Node();
		};
		std::map<long long, Node> nodes;
		std::vector<long long> roots_list;
		std::multimap<std::string, long long> by_label;
		std::multimap<long long, long long> by_value;
		long long next_id_value;
		void detach_from_parent(long long id);
		void erase_indexes(long long id, const Node &node);
		void insert_indexes(long long id, const Node &node);
	};
}

using namespace n_tree_db;

#endif
