#ifndef NORETURN_H
#define NORETURN_H

#include "keyword.h"

namespace n_noreturn {
	class Cnoreturn :public n_keyword::Ckeyword
	{
	public:
		Cnoreturn();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_noreturn;

#endif
