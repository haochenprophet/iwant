#ifndef FI_H
#define FI_H

#include "keyword.h"

namespace n_fi {
	class Cfi :public n_keyword::Ckeyword
	{
	public:
		Cfi();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_fi;

#endif
