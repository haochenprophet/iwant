#ifndef USHORT_H
#define USHORT_H

#include "keyword.h"

namespace n_ushort {
	class Cushort :public n_keyword::Ckeyword
	{
	public:
		Cushort();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_ushort;

#endif
