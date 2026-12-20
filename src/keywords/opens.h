#ifndef OPENS_H
#define OPENS_H

#include "keyword.h"

namespace n_opens {
	class Copens :public n_keyword::Ckeyword
	{
	public:
		Copens();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_opens;

#endif
