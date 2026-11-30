#ifndef ELIF_H
#define ELIF_H

#include "keyword.h"

namespace n_elif {
	class Celif :public n_keyword::Ckeyword
	{
	public:
		Celif();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_elif;

#endif
