#ifndef M_H
#define M_H

#include "keyword.h"

namespace n_m {
	class Cm :public n_keyword::Ckeyword
	{
	public:
		Cm();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_m;

#endif
