#ifndef END_H
#define END_H

#include "keyword.h"

namespace n_end {
	class Cend :public n_keyword::Ckeyword
	{
	public:
		Cend();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_end;

#endif
