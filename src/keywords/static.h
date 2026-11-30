#ifndef STATIC_H
#define STATIC_H

#include "keyword.h"

namespace n_static {
	class Cstatic :public n_keyword::Ckeyword
	{
	public:
		Cstatic();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_static;

#endif
