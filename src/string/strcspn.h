#ifndef STRCSPN_H
#define STRCSPN_H

#include "object/object.h"
#include <string.h>

namespace n_strcspn {
	class Cstrcspn :public Object
	{
	public:
		Cstrcspn();
		~Cstrcspn();
		int my_init(void *p=nullptr);
		static size_t strcspn_c(const char* s, const char* reject);
	};
}

using namespace n_strcspn;

#endif
