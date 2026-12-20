#ifndef UNKNOWN_H
#define UNKNOWN_H

#include "keyword.h"

namespace n_unknown {
	class Cunknown :public n_keyword::Ckeyword
	{
	public:
		Cunknown();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_unknown;

#endif
