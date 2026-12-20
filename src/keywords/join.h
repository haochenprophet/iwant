#ifndef JOIN_H
#define JOIN_H

#include "keyword.h"

namespace n_join {
	class Cjoin :public n_keyword::Ckeyword
	{
	public:
		Cjoin();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_join;

#endif
