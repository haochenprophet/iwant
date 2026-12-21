// Validation-only minimal Object stub for ai/tree-class/validation.
// Not product code: it mirrors only the Object surface consumed by src/tree.
#ifndef OBJECT_H
#define OBJECT_H

#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iostream>
#include <list>
#include <map>
#include <string>
#include <vector>

using std::string;
using std::endl;

#ifndef WHERE_I
#define WHERE_I ((void)0)
#endif

union Udata
{
	struct { long l; } data;
	unsigned long long ull;
};

namespace n_relation {
	enum class RelationType
	{
		none = 0,
		time,
		human,
		logic,
		mathematics,
		code,
		positional,
	};

	class Orelation
	{
	public:
		RelationType type;
		void *parameter;
		Orelation() : type(RelationType::none), parameter(nullptr) {}
	};
}
using namespace n_relation;

namespace n_object {

	class Ocoord
	{
	public:
		double x;
		double y;
		double z;
		Ocoord() : x(0), y(0), z(0) {}
	};

	class ObjectRelation
	{
	public:
		void *obj;
		Orelation *relation;
		ObjectRelation(void *o = nullptr, Orelation *r = nullptr) : obj(o), relation(r) {}
	};
	typedef std::list<ObjectRelation *> LIST_OBJ_RELATION;

	class Object
	{
	public:
		long id;
		string name;
		string alias;
		string package;
		string description;
		unsigned long long action;
		long long priority;
		int count;
		int silent;
		int error;
		int main_return_value;
		Ocoord coord;
		time_t start_time;
		time_t at_time;
		time_t end_time;
		std::list<void *> family;
		LIST_OBJ_RELATION l_relation;
	public:
		Object();
		virtual ~Object();
		virtual int my_init(void *p = nullptr);
		virtual size_t my_size();
		long my_id();
		char *my_uuid();
		void addMe(Object *o = nullptr);
		void removeMe(void *item);
	};

}

using namespace n_object;

#endif
