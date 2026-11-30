#ifndef INT_H
#define INT_H

#include "keyword.h"

namespace n_int {
	class Cint :public n_keyword::Ckeyword
	{
	public:
		Cint();
		int my_init(void *p=nullptr);
	};
}

using namespace n_int;

#endif
