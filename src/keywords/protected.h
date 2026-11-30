#ifndef PROTECTED_H
#define PROTECTED_H

#include "keyword.h"

namespace n_protected {
	class Cprotected :public n_keyword::Ckeyword
	{
	public:
		Cprotected();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_protected;

#endif
