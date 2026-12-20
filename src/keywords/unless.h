#ifndef UNLESS_H
#define UNLESS_H

#include "keyword.h"

namespace n_unless {
	class Cunless :public n_keyword::Ckeyword
	{
	public:
		Cunless();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_unless;

#endif
