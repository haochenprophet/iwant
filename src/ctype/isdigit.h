#ifndef ISDIGIT_H
#define ISDIGIT_H

#include "object/object.h"
#include <ctype.h>

namespace n_isdigit {
	class Cisdigit :public Object
	{
	public:
		Cisdigit();
		~Cisdigit();
		int my_init(void *p=nullptr);
		static int isdigit_c(int ch);
	};
}

using namespace n_isdigit;

#endif
