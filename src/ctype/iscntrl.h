#ifndef ISCNTRL_H
#define ISCNTRL_H

#include "object/object.h"
#include <ctype.h>

namespace n_iscntrl {
	class Ciscntrl :public Object
	{
	public:
		Ciscntrl();
		~Ciscntrl();
		int my_init(void *p=nullptr);
		static int iscntrl_c(int ch);
	};
}

using namespace n_iscntrl;

#endif
