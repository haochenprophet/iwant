#ifndef TYPENAME_H
#define TYPENAME_H

#include "keyword.h"

namespace n_typename {
	class Ctypename :public n_keyword::Ckeyword
	{
	public:
		Ctypename();
		int my_init(void *p=nullptr);
	};
}

using namespace n_typename;

#endif
