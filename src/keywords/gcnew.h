#ifndef GCNEW_H
#define GCNEW_H

#include "keyword.h"

namespace n_gcnew {
	class Cgcnew :public n_keyword::Ckeyword
	{
	public:
		Cgcnew();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_gcnew;

#endif
