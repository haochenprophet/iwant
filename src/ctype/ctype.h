#ifndef CTYPE_H
#define CTYPE_H

#include "object/object.h"

namespace n_ctype {
	class Cctype :public Object
	{
	public:
		Cctype();
		~Cctype();
		int my_init(void *p=nullptr);
		void add_global_objects(Object* p);
	};
}

using namespace n_ctype;

#endif
