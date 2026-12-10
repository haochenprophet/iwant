#ifndef IWANT_TIME_H
#define IWANT_TIME_H

#include "object/object.h"

namespace n_iwant_time {
	class Ciwant_time :public Object
	{
	public:
		Ciwant_time();
		~Ciwant_time();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ciwant_time); }
	};
}

using namespace n_iwant_time;

#endif
