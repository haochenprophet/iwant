#ifndef STRICTFP_H
#define STRICTFP_H

#include "keyword.h"

namespace n_strictfp {
	class Cstrictfp :public n_keyword::Ckeyword
	{
	public:
		Cstrictfp();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_strictfp;

#endif
