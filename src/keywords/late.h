#ifndef LATE_H
#define LATE_H

#include "keyword.h"

namespace n_late {
	class Clate :public n_keyword::Ckeyword
	{
	public:
		Clate();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_late;

#endif
