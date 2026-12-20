#ifndef PARFOR_H
#define PARFOR_H

#include "keyword.h"

namespace n_parfor {
	class Cparfor :public n_keyword::Ckeyword
	{
	public:
		Cparfor();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_parfor;

#endif
