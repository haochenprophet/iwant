#ifndef SAFECAST_H
#define SAFECAST_H

#include "keyword.h"

namespace n_safecast {
	class Csafecast :public n_keyword::Ckeyword
	{
	public:
		Csafecast();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_safecast;

#endif
