#ifndef THIS_H
#define THIS_H

#include "keyword.h"

namespace n_this {
	class Cthis :public n_keyword::Ckeyword
	{
	public:
		Cthis();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_this;

#endif
