#ifndef IMPLEMENTS_H
#define IMPLEMENTS_H

#include "keyword.h"

namespace n_implements {
	class Cimplements :public n_keyword::Ckeyword
	{
	public:
		Cimplements();
		int my_init(void *p=nullptr);
	};
}

using namespace n_implements;

#endif
