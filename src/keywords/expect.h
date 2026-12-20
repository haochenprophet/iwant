#ifndef EXPECT_H
#define EXPECT_H

#include "keyword.h"

namespace n_expect {
	class Cexpect :public n_keyword::Ckeyword
	{
	public:
		Cexpect();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_expect;

#endif
