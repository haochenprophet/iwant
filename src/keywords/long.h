#ifndef LONG_H
#define LONG_H

#include "keyword.h"

namespace n_long {
	class Clong :public n_keyword::Ckeyword
	{
	public:
		Clong();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_long;

#endif
