#ifndef GIVEN_H
#define GIVEN_H

#include "keyword.h"

namespace n_given {
	class Cgiven :public n_keyword::Ckeyword
	{
	public:
		Cgiven();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_given;

#endif
