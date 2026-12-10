#ifndef CWCHAR_H
#define CWCHAR_H

#include "object/object.h"

namespace n_wchar {
	class Cwchar :public Object
	{
	public:
		Cwchar();
		~Cwchar();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwchar); }
		void add_global_objects(Object* p);
	};
}

using namespace n_wchar;

#endif
