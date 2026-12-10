#ifndef ISUPPER_H
#define ISUPPER_H

#include "object/object.h"
#include <ctype.h>

namespace n_isupper {
	class Cisupper :public Object
	{
	public:
		Cisupper();
		~Cisupper();
		int my_init(void *p=nullptr);
		static int isupper_c(int ch);
	};
}

using namespace n_isupper;

#endif
