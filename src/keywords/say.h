#ifndef SAY_H
#define SAY_H

#include "keyword.h"

namespace n_say {
	class Csay :public n_keyword::Ckeyword
	{
	public:
		Csay();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_say;

#endif
