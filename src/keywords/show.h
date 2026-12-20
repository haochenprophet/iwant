#ifndef SHOW_H
#define SHOW_H

#include "keyword.h"

namespace n_show {
	class Cshow :public n_keyword::Ckeyword
	{
	public:
		Cshow();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_show;

#endif
