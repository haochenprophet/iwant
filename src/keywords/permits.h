#ifndef PERMITS_H
#define PERMITS_H

#include "keyword.h"

namespace n_permits {
	class Cpermits :public n_keyword::Ckeyword
	{
	public:
		Cpermits();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_permits;

#endif
