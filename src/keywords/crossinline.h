#ifndef CROSSINLINE_H
#define CROSSINLINE_H

#include "keyword.h"

namespace n_crossinline {
	class Ccrossinline :public n_keyword::Ckeyword
	{
	public:
		Ccrossinline();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_crossinline;

#endif
