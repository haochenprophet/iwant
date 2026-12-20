#ifndef RETRY_H
#define RETRY_H

#include "keyword.h"

namespace n_retry {
	class Cretry :public n_keyword::Ckeyword
	{
	public:
		Cretry();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_retry;

#endif
