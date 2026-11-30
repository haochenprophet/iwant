#ifndef AND_H
#define AND_H

#include "keyword.h"

namespace n_and {
	class Cand :public n_keyword::Ckeyword
	{
	public:
		Cand();
		int my_init(void *p=nullptr);
	};
}

using namespace n_and;

#endif
