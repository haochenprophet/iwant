#ifndef ON_H
#define ON_H

#include "keyword.h"

namespace n_on {
	class Con :public n_keyword::Ckeyword
	{
	public:
		Con();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_on;

#endif
