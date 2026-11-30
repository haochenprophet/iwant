#ifndef REQUIRES_H
#define REQUIRES_H

#include "keyword.h"

namespace n_requires {
	class Crequires :public n_keyword::Ckeyword
	{
	public:
		Crequires();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_requires;

#endif
