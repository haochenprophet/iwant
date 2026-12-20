#ifndef TAILREC_H
#define TAILREC_H

#include "keyword.h"

namespace n_tailrec {
	class Ctailrec :public n_keyword::Ckeyword
	{
	public:
		Ctailrec();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_tailrec;

#endif
