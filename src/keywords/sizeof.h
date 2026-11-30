#ifndef SIZEOF_H
#define SIZEOF_H

#include "keyword.h"

namespace n_sizeof {
	class Csizeof :public n_keyword::Ckeyword
	{
	public:
		Csizeof();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_sizeof;

#endif
