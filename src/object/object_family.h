#ifndef OBJECT_FAMILY_H
#define OBJECT_FAMILY_H

#include <string>
#include <list>
#include <map>
#include <set>

/*
 Round 015: rebuild family order from sibling links.
 Rows carry (uuid, nextsibling); order starts at firstchild and follows nextsibling.
 Pure functions: no Object dependency, offline testable.
 Guards: cycles, broken links, duplicate uuid.
*/

namespace n_object_family {

	struct FamilyRow
	{
		std::string uuid;
		std::string nextsibling;
		FamilyRow() {}
		FamilyRow(const char *u, const char *n) : uuid(u ? u : ""), nextsibling(n ? n : "") {}
	};

	inline int order_children(const char *first_uuid, const std::list<FamilyRow> &rows,
		std::list<std::string> &out)
	{
		if (first_uuid == nullptr || first_uuid[0] == 0) return 0;

		std::map<std::string, const FamilyRow *> index;
		std::list<FamilyRow>::const_iterator it;
		for (it = rows.begin(); it != rows.end(); ++it) index[it->uuid] = &(*it);

		std::set<std::string> visited;
		std::string cur = first_uuid;
		int n = 0;
		while (!cur.empty())
		{
			if (visited.count(cur) != 0) break;//cycle
			visited.insert(cur);
			out.push_back(cur);
			n++;

			std::map<std::string, const FamilyRow *>::iterator f = index.find(cur);
			if (f == index.end()) break;//broken link
			cur = f->second->nextsibling;
		}
		return n;
	}

}//namespace n_object_family

#endif
