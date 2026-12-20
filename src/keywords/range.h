#ifndef RANGE_H
#define RANGE_H

#include "keyword.h"

namespace n_range {
	class Crange :public n_keyword::Ckeyword
	{
	public:
		Crange();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_range;

#endif
