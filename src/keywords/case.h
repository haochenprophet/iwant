#ifndef CASE_H
#define CASE_H

#include "keyword.h"

namespace n_case {
	class Ccase :public n_keyword::Ckeyword
	{
	public:
		Ccase();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_case;

#endif
