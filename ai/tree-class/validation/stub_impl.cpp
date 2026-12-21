#include "object/object.h"

namespace n_object {

	static long tree_stub_object_id = 0;

	Object::Object()
	{
		this->id = ++tree_stub_object_id;
		this->name = "Object";
		this->alias = "Object";
		this->package.clear();
		this->description.clear();
		this->action = 0;
		this->priority = 0;
		this->count = 0;
		this->silent = 0;
		this->error = 0;
		this->main_return_value = 0;
		this->coord = Ocoord();
		this->start_time = 0;
		this->at_time = 0;
		this->end_time = 0;
	}

	Object::~Object()
	{
	}

	int Object::my_init(void *p)
	{
		(void)p;
		return 0;
	}

	size_t Object::my_size()
	{
		return sizeof(Object);
	}

	long Object::my_id()
	{
		return this->id;
	}

	char *Object::my_uuid()
	{
		static char buf[64];
		snprintf(buf, sizeof(buf), "obj-%ld", this->id);
		return buf;
	}

	void Object::addMe(Object *o)
	{
		if (o == nullptr) return;
		for (std::list<void *>::iterator it = this->family.begin(); it != this->family.end(); ++it)
		{
			if (*it == o) return;
		}
		this->family.push_back((void *)o);
	}

	void Object::removeMe(void *item)
	{
		for (std::list<void *>::iterator it = this->family.begin(); it != this->family.end(); ++it)
		{
			if (*it == item) { this->family.erase(it); return; }
		}
	}

}
