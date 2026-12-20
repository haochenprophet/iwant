#ifndef ENSURE_H
#define ENSURE_H

#include "keyword.h"

namespace n_ensure {
	class Censure :public n_keyword::Ckeyword
	{
	public:
		Censure();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_ensure;

#endif
