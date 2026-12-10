#ifndef ISLOWER_H
#define ISLOWER_H

#include "object/object.h"
#include <ctype.h>

namespace n_islower {
	class Cislower :public Object
	{
	public:
		Cislower();
		~Cislower();
		int my_init(void *p=nullptr);
		static int islower_c(int ch);
	};
}

using namespace n_islower;

#endif
