#ifndef NEXT_H
#define NEXT_H

#include "keyword.h"

namespace n_next {
	class Cnext :public n_keyword::Ckeyword
	{
	public:
		Cnext();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_next;

#endif
