#ifndef IWANT_ACTION_H
#define IWANT_ACTION_H

#include "object/object.h"

namespace n_iwant_action {
	class Ciwant_action :public Object
	{
	public:
		Ciwant_action();
		~Ciwant_action();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ciwant_action); }
	};
}

using namespace n_iwant_action;

#endif
