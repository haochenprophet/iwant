#ifndef NOT_H
#define NOT_H

#include "keyword.h"

namespace n_not {
	class Cnot :public n_keyword::Ckeyword
	{
	public:
		Cnot();
		int my_init(void *p=nullptr);
	};
}

using namespace n_not;

#endif
