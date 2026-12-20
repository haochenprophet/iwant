#ifndef ULIMIT_H
#define ULIMIT_H

#include "keyword.h"

namespace n_ulimit {
	class Culimit :public n_keyword::Ckeyword
	{
	public:
		Culimit();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_ulimit;

#endif
