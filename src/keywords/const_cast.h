#ifndef CONST_CAST_H
#define CONST_CAST_H

#include "keyword.h"

namespace n_const_cast {
	class Cconst_cast :public n_keyword::Ckeyword
	{
	public:
		Cconst_cast();
		int my_init(void *p=nullptr);
	};
}

using namespace n_const_cast;

#endif
