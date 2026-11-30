#ifndef NULLPTR_H
#define NULLPTR_H

#include "keyword.h"

namespace n_nullptr {
	class Cnullptr :public n_keyword::Ckeyword
	{
	public:
		Cnullptr();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_nullptr;

#endif
