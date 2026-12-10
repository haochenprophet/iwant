#ifndef IWANT_INTEGRAL_H
#define IWANT_INTEGRAL_H

#include "object/object.h"

namespace n_iwant_integral {
	class Ciwant_integral :public Object
	{
	public:
		Ciwant_integral();
		~Ciwant_integral();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ciwant_integral); }
	};
}

using namespace n_iwant_integral;

#endif
