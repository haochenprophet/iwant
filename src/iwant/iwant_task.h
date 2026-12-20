#ifndef IWANT_IWANT_TASK_H
#define IWANT_IWANT_TASK_H

#include "object/object.h"

namespace n_iwant_task {
	class Ciwant_task :public Object
	{
	public:
		Ciwant_task();
		~Ciwant_task();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ciwant_task); }
	};
}

using namespace n_iwant_task;

#endif
