#ifndef COPROC_H
#define COPROC_H

#include "keyword.h"

namespace n_coproc {
	class Ccoproc :public n_keyword::Ckeyword
	{
	public:
		Ccoproc();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_coproc;

#endif
