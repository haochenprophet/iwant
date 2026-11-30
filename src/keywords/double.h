#ifndef DOUBLE_H
#define DOUBLE_H

#include "keyword.h"

namespace n_double {
	class Cdouble :public n_keyword::Ckeyword
	{
	public:
		Cdouble();
		int my_init(void *p=nullptr);
	};
}

using namespace n_double;

#endif
