#ifndef TRANSIENT_H
#define TRANSIENT_H

#include "keyword.h"

namespace n_transient {
	class Ctransient :public n_keyword::Ckeyword
	{
	public:
		Ctransient();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_transient;

#endif
