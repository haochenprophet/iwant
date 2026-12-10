#ifndef IWANT_MEMORY_H
#define IWANT_MEMORY_H

#include "object/object.h"

namespace n_iwant_memory {
	class Ciwant_memory :public Object
	{
	public:
		Ciwant_memory();
		~Ciwant_memory();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ciwant_memory); }
	};
}

using namespace n_iwant_memory;

#endif
