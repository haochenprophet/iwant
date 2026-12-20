#ifndef BG_H
#define BG_H

#include "keyword.h"

namespace n_bg {
	class Cbg :public n_keyword::Ckeyword
	{
	public:
		Cbg();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_bg;

#endif
