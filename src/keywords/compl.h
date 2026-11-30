#ifndef COMPL_H
#define COMPL_H

#include "keyword.h"

namespace n_compl {
	class Ccompl :public n_keyword::Ckeyword
	{
	public:
		Ccompl();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_compl;

#endif
