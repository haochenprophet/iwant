#ifndef TREE_DB_H
#define TREE_DB_H

#include "tree.h"

#include <map>
#include <string>
#include <vector>

namespace n_tree_db {

	//In-memory tree store with a versioned tree_db/1 JSON file format. Each entry
	//keeps a serialized tree plus kind/name/version/time metadata; get() rebuilds
	//a Ctree, including source/tokens/diagnostics for code trees.
	class Ctree_db :public Object
	{
	public:
		struct Entry
		{
			std::string id;
			std::string kind;
			std::string name;
			long long version;
			long long updated_at;
			std::string json;
			Entry() : version(0), updated_at(0) {}
		};
		std::map<std::string, Entry> entries;
	public:
		Ctree_db();
		~Ctree_db();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ctree_db); }

		int put(const std::string &id, const Ctree &tree, const std::string &kind = "");
		int get(const std::string &id, Ctree &out) const;
		bool has(const std::string &id) const;
		int remove(const std::string &id);
		std::vector<std::string> ids() const;
		size_t count() const { return this->entries.size(); }
		int save(const std::string &path) const;
		int load(const std::string &path, std::string *error = nullptr);
	};

}

using namespace n_tree_db;

#endif
