#ifndef MY_H
#define MY_H

#include "keyword.h"

namespace n_my {
	class Cmy :public n_keyword::Ckeyword
	{
	public:
		Cmy();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_my;

#endif
