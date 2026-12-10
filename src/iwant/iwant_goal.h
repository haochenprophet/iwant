#ifndef IWANT_GOAL_H
#define IWANT_GOAL_H

#include "object/object.h"

namespace n_iwant_goal {
	class Ciwant_goal :public Object
	{
	public:
		Ciwant_goal();
		~Ciwant_goal();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ciwant_goal); }
	};
}

using namespace n_iwant_goal;

#endif
