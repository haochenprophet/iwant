#ifndef K_TIME_H
#define K_TIME_H

#include "keyword.h"

namespace n_k_time {
	class CKtime :public n_keyword::Ckeyword
	{
	public:
		CKtime();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_time;

#endif
