#ifndef CSTRING_H
#define CSTRING_H

#include "object/object.h"

namespace n_string {
	class Cstring :public Object
	{
	public:
		Cstring();
		~Cstring();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cstring); }
		void add_global_objects(Object* p);
	};
}

using namespace n_string;

#endif
