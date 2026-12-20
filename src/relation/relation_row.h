#ifndef RELATION_ROW_H
#define RELATION_ROW_H

#include "relation.h"
#include <string.h>
#include <string>
#include <list>

/*
 Round 014: relation rows as data (uuid, relationship, value_uuid).
 Pure functions: no Object dependency, so loading rules can be tested offline.
*/

namespace n_relation {

	struct RelationRow
	{
		std::string uuid;       //source object uuid
		std::string type;       //relationship name
		std::string value_uuid; //target object uuid
		RelationRow() {}
		RelationRow(const char *u, const char *t, const char *v)
			: uuid(u ? u : ""), type(t ? t : ""), value_uuid(v ? v : "") {}
	};

	inline RelationType relation_type_from_name(const char *name)
	{
		if (name == nullptr) return RelationType::none;
		if (strcmp(name, "time") == 0) return RelationType::time;
		if (strcmp(name, "human") == 0) return RelationType::human;
		if (strcmp(name, "logic") == 0) return RelationType::logic;
		if (strcmp(name, "mathematics") == 0) return RelationType::mathematics;
		if (strcmp(name, "code") == 0) return RelationType::code;
		if (strcmp(name, "positional") == 0) return RelationType::positional;
		return RelationType::none;
	}

	inline const char *relation_type_name(RelationType t)
	{
		if (t == RelationType::time) return "time";
		if (t == RelationType::human) return "human";
		if (t == RelationType::logic) return "logic";
		if (t == RelationType::mathematics) return "mathematics";
		if (t == RelationType::code) return "code";
		if (t == RelationType::positional) return "positional";
		return "none";
	}

	//collect rows whose source uuid matches; keeps order
	inline int filter_relation_rows(const std::list<RelationRow> &rows, const char *source_uuid,
		std::list<RelationRow> &out)
	{
		int n = 0;
		if (source_uuid == nullptr) return 0;
		std::list<RelationRow>::const_iterator it;
		for (it = rows.begin(); it != rows.end(); ++it)
		{
			if (it->uuid != source_uuid) continue;
			if (it->value_uuid.empty()) continue;//target required
			out.push_back(*it);
			n++;
		}
		return n;
	}

}//namespace n_relation

#endif
