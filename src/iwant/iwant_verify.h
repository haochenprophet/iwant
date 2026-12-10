#ifndef IWANT_VERIFY_H
#define IWANT_VERIFY_H

#include "object/object.h"

namespace n_iwant_verify {
	class Ciwant_verify :public Object
	{
	public:
		Ciwant_verify();
		~Ciwant_verify();
		int my_init(void *p=nullptr);
		size_t my_size() {return sizeof(Ciwant_verify); }
	};
}

using namespace n_iwant_verify;

#endif
