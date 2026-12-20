#ifndef BORROWING_H
#define BORROWING_H

#include "keyword.h"

namespace n_borrowing {
	class Cborrowing :public n_keyword::Ckeyword
	{
	public:
		Cborrowing();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_borrowing;

#endif
