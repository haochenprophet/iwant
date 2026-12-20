#ifndef RIGHT_H
#define RIGHT_H

#include "keyword.h"

namespace n_right {
	class Cright :public n_keyword::Ckeyword
	{
	public:
		Cright();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_right;

#endif
