#ifndef IWANT_DATA_H
#define IWANT_DATA_H

#include "object/object.h"

namespace n_iwant_data {
	class Ciwant_data :public Object
	{
	public:
		Ciwant_data();
		~Ciwant_data();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ciwant_data); }
	};
}

using namespace n_iwant_data;

#endif
