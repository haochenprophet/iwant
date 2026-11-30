#ifndef STRICTFP_H
#define STRICTFP_H

#include "keyword.h"

namespace n_strictfp {
	class Cstrictfp :public n_keyword::Ckeyword
	{
	public:
		Cstrictfp();
		int my_init(void *p=nullptr);
	};
}

using namespace n_strictfp;

#endif
