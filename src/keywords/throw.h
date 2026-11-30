#ifndef THROW_H
#define THROW_H

#include "keyword.h"

namespace n_throw {
	class Cthrow :public n_keyword::Ckeyword
	{
	public:
		Cthrow();
		int my_init(void *p=nullptr);
	};
}

using namespace n_throw;

#endif
