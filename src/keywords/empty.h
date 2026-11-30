#ifndef EMPTY_H
#define EMPTY_H

#include "keyword.h"

namespace n_empty {
	class Cempty :public n_keyword::Ckeyword
	{
	public:
		Cempty();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_empty;

#endif
