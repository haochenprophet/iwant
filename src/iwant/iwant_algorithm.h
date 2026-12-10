#ifndef IWANT_ALGORITHM_H
#define IWANT_ALGORITHM_H

#include "object/object.h"

namespace n_iwant_algorithm {
	class Ciwant_algorithm :public Object
	{
	public:
		Ciwant_algorithm();
		~Ciwant_algorithm();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ciwant_algorithm); }
	};
}

using namespace n_iwant_algorithm;

#endif
