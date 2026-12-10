#ifndef IWANT_FUNCTION_H
#define IWANT_FUNCTION_H

#include "object/object.h"

namespace n_iwant_function {
	class Ciwant_function :public Object
	{
	public:
		Ciwant_function();
		~Ciwant_function();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ciwant_function); }
	};
}

using namespace n_iwant_function;

#endif
