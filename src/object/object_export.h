#ifndef OBJECT_EXPORT_H
#define OBJECT_EXPORT_H

#include "object/object.h"
#include "relation/relation_row.h"
#include "object/object_family.h"
#include "object/object_row.h"
#include <list>
#include <string>

/*
 Round 022: write side of the graph (object -> rows).
 Header-only free functions so the export can be tested without new TUs.

   export_relations(src) -> (src.uuid, type, target.uuid) rows
   export_family(parent) -> (child.uuid, nextsibling.uuid) rows, in family order
   export_object_state(o) -> payload JSON (Round 012)
*/

namespace n_object_export {

	inline int export_relations(Object *src, std::list<n_relation::RelationRow> &out)
	{
		if (src == nullptr) return -1;
		int n = 0;
		LIST_OBJ_RELATION::iterator it;
		for (it = src->l_relation.begin(); it != src->l_relation.end(); ++it)
		{
			ObjectRelation *er = (ObjectRelation *)(*it);
			if (er == nullptr || er->relation == nullptr || er->obj == nullptr) continue;
			Object *target = (Object *)er->obj;
			out.push_back(n_relation::RelationRow(src->uuid.c_str(),
				n_relation::relation_type_name(er->relation->type), target->uuid.c_str()));
			n++;
		}
		return n;
	}

	inline int export_family(Object *parent, std::list<n_object_family::FamilyRow> &out)
	{
		if (parent == nullptr) return -1;
		std::list<Object *> seq;
		LIST_FAMILY::iterator it;
		for (it = parent->family.begin(); it != parent->family.end(); ++it)
			seq.push_back((Object *)(*it));

		int n = 0;
		std::list<Object *>::iterator s = seq.begin();
		for (; s != seq.end(); ++s)
		{
			std::list<Object *>::iterator nx = s;
			++nx;
			out.push_back(n_object_family::FamilyRow((*s)->uuid.c_str(),
				(nx != seq.end()) ? (*nx)->uuid.c_str() : ""));
			n++;
		}
		return n;
	}

	//Round 023: object row SQL. class_name is supplied by the caller:
	//Object stores the instance name, not the class name (see Round 023 notes).
	inline std::string export_object_sql(Object *o, const char *class_name)
	{
		if (o == nullptr) return std::string();
		return n_object_row::object_insert_sql(o->uuid.c_str(), o->name.c_str(), class_name,
			(unsigned long long)o->action, o->payload().c_str());
	}

	inline std::string export_object_state(Object *o)
	{
		if (o == nullptr) return std::string();
		return o->payload();
	}

}//namespace n_object_export

#endif
