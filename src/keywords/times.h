#ifndef TIMES_H
#define TIMES_H

#include "keyword.h"

namespace n_times {
	class Ctimes :public n_keyword::Ckeyword
	{
	public:
		Ctimes();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_times;

#endif
