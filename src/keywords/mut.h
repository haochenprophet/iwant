#ifndef MUT_H
#define MUT_H

#include "keyword.h"

namespace n_mut {
	class Cmut :public n_keyword::Ckeyword
	{
	public:
		Cmut();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_mut;

#endif
