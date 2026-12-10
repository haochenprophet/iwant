#ifndef IWANT_RESOURCE_H
#define IWANT_RESOURCE_H

#include "object/object.h"

namespace n_iwant_resource {
	class Ciwant_resource :public Object
	{
	public:
		Ciwant_resource();
		~Ciwant_resource();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ciwant_resource); }
	};
}

using namespace n_iwant_resource;

#endif
