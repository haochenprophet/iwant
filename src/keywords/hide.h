#ifndef HIDE_H
#define HIDE_H

#include "keyword.h"

namespace n_hide {
	class Chide :public n_keyword::Ckeyword
	{
	public:
		Chide();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_hide;

#endif
