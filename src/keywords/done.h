#ifndef DONE_H
#define DONE_H

#include "keyword.h"

namespace n_done {
	class Cdone :public n_keyword::Ckeyword
	{
	public:
		Cdone();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_done;

#endif
