#ifndef ISBLANK_H
#define ISBLANK_H

#include "object/object.h"
#include <ctype.h>

namespace n_isblank {
	class Cisblank :public Object
	{
	public:
		Cisblank();
		~Cisblank();
		int my_init(void *p=nullptr);
		static int isblank_c(int ch);
	};
}

using namespace n_isblank;

#endif
