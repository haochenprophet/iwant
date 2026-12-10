#ifndef ISPUNCT_H
#define ISPUNCT_H

#include "object/object.h"
#include <ctype.h>

namespace n_ispunct {
	class Cispunct :public Object
	{
	public:
		Cispunct();
		~Cispunct();
		int my_init(void *p=nullptr);
		static int ispunct_c(int ch);
	};
}

using namespace n_ispunct;

#endif
