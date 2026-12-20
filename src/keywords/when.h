#ifndef WHEN_H
#define WHEN_H

#include "keyword.h"

namespace n_when {
	class Cwhen :public n_keyword::Ckeyword
	{
	public:
		Cwhen();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_when;

#endif
