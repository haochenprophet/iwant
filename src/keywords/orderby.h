#ifndef ORDERBY_H
#define ORDERBY_H

#include "keyword.h"

namespace n_orderby {
	class Corderby :public n_keyword::Ckeyword
	{
	public:
		Corderby();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_orderby;

#endif
