#ifndef TOLOWER_H
#define TOLOWER_H

#include "object/object.h"
#include <ctype.h>

namespace n_tolower {
	class Ctolower :public Object
	{
	public:
		Ctolower();
		~Ctolower();
		int my_init(void *p=nullptr);
		static int tolower_c(int ch);
	};
}

using namespace n_tolower;

#endif
