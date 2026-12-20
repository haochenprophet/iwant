#ifndef DISTRIBUTED_H
#define DISTRIBUTED_H

#include "keyword.h"

namespace n_distributed {
	class Cdistributed :public n_keyword::Ckeyword
	{
	public:
		Cdistributed();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_distributed;

#endif
