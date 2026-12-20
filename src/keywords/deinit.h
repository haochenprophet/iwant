#ifndef DEINIT_H
#define DEINIT_H

#include "keyword.h"

namespace n_deinit {
	class Cdeinit :public n_keyword::Ckeyword
	{
	public:
		Cdeinit();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_deinit;

#endif
