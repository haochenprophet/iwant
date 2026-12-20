#ifndef SYNC_H
#define SYNC_H

#include "keyword.h"

namespace n_sync {
	class Csync :public n_keyword::Ckeyword
	{
	public:
		Csync();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_sync;

#endif
