#ifndef BASE_H
#define BASE_H

#include "keyword.h"

namespace n_base {
	class Cbase :public n_keyword::Ckeyword
	{
	public:
		Cbase();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_base;

#endif
