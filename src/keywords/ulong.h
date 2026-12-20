#ifndef ULONG_H
#define ULONG_H

#include "keyword.h"

namespace n_ulong {
	class Culong :public n_keyword::Ckeyword
	{
	public:
		Culong();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_ulong;

#endif
