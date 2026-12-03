#ifndef RELATION_CLASS_H 
#define RELATION_CLASS_H

#include "object/object.h"
#include "relation.h"
#include "relation_action.h"
#include "relation_row.h"
#include <list>
#include <map>

namespace n_relation {
	class Crelation :public Object
	{
	public:
		string s_target;//command parameter: target object name/alias
		string s_type;  //command parameter: relation type name
		std::list<Orelation *> owned;//relations allocated by this command object
	public:
		Crelation();
		~Crelation();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Crelation); }

		//actions
		int add(void *p=nullptr);
		int list(void *p=nullptr);
		int find(void *p=nullptr);
		int clear(void *p=nullptr);
		int who_cmd(void *p=nullptr);//Round 007 reverse query (name avoids hiding Object::who)
		int to_sql(void *p=nullptr);//Round 008: emit INSERT rows (persistence, pure function)
		int help(void *p=nullptr);

		//helpers
		int attach_rows(Object *source, const std::list<RelationRow> &rows,
			std::map<std::string, Object *> &by_uuid, int *missing = nullptr);//Round 014: row loading
		Object *find_target();
		Orelation *new_relation(RelationType t);
		const char *type_name(RelationType t);
		int type_from_name(const char *name, RelationType *out);

		//command object protocol
		int set_action_parameter(int argc, char *argv[]);
		int do_action(void *a=nullptr);
		int deal_cmd(int argc, char *argv[]);
	};
}
using namespace n_relation;

#endif
