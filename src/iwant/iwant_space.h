#ifndef IWANT_SPACE_H
#define IWANT_SPACE_H

#include "object/object.h"

namespace n_iwant_space {
	class Ciwant_space :public Object
	{
	public:
		Ciwant_space();
		~Ciwant_space();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ciwant_space); }
	};
}

using namespace n_iwant_space;

#endif
