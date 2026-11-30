#ifndef PASS_H
#define PASS_H

#include "keyword.h"

namespace n_pass {
	class Cpass :public n_keyword::Ckeyword
	{
	public:
		Cpass();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_pass;

#endif
