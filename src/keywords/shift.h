#ifndef SHIFT_H
#define SHIFT_H

#include "keyword.h"

namespace n_shift {
	class Cshift :public n_keyword::Ckeyword
	{
	public:
		Cshift();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_shift;

#endif
