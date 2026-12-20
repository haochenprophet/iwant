#ifndef TRAP_H
#define TRAP_H

#include "keyword.h"

namespace n_trap {
	class Ctrap :public n_keyword::Ckeyword
	{
	public:
		Ctrap();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_trap;

#endif
