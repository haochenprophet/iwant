#ifndef TRY_H
#define TRY_H

#include "keyword.h"

namespace n_try {
	class Ctry :public n_keyword::Ckeyword
	{
	public:
		Ctry();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_try;

#endif
