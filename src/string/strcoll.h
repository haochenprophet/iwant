#ifndef STRCOLL_H
#define STRCOLL_H

#include "object/object.h"
#include <string.h>

namespace n_strcoll {
	class Cstrcoll :public Object
	{
	public:
		Cstrcoll();
		~Cstrcoll();
		int my_init(void *p=nullptr);
		static int strcoll_c(const char* s1, const char* s2);
	};
}

using namespace n_strcoll;

#endif
