#ifndef STRSPN_H
#define STRSPN_H

#include "object/object.h"
#include <string.h>

namespace n_strspn {
	class Cstrspn :public Object
	{
	public:
		Cstrspn();
		~Cstrspn();
		int my_init(void *p=nullptr);
		static size_t strspn_c(const char* s, const char* accept);
	};
}

using namespace n_strspn;

#endif
