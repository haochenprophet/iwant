#ifndef USES_H
#define USES_H

#include "keyword.h"

namespace n_uses {
	class Cuses :public n_keyword::Ckeyword
	{
	public:
		Cuses();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_uses;

#endif
