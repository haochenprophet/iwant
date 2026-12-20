#ifndef LAST_H
#define LAST_H

#include "keyword.h"

namespace n_last {
	class Clast :public n_keyword::Ckeyword
	{
	public:
		Clast();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_last;

#endif
