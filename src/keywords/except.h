#ifndef EXCEPT_H
#define EXCEPT_H

#include "keyword.h"

namespace n_except {
	class Cexcept :public n_keyword::Ckeyword
	{
	public:
		Cexcept();
		int my_init(void *p=nullptr);
	};
}

using namespace n_except;

#endif
