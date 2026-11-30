#ifndef NONE_H
#define NONE_H

#include "keyword.h"

namespace n_none {
	class Cnone :public n_keyword::Ckeyword
	{
	public:
		Cnone();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_none;

#endif
