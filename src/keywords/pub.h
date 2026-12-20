#ifndef PUB_H
#define PUB_H

#include "keyword.h"

namespace n_pub {
	class Cpub :public n_keyword::Ckeyword
	{
	public:
		Cpub();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_pub;

#endif
