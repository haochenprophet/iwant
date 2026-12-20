#ifndef S_H
#define S_H

#include "keyword.h"

namespace n_s {
	class Cs :public n_keyword::Ckeyword
	{
	public:
		Cs();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_s;

#endif
