#ifndef TOUPPER_H
#define TOUPPER_H

#include "object/object.h"
#include <ctype.h>

namespace n_toupper {
	class Ctoupper :public Object
	{
	public:
		Ctoupper();
		~Ctoupper();
		int my_init(void *p=nullptr);
		static int toupper_c(int ch);
	};
}

using namespace n_toupper;

#endif
