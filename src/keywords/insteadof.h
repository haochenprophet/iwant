#ifndef INSTEADOF_H
#define INSTEADOF_H

#include "keyword.h"

namespace n_insteadof {
	class Cinsteadof :public n_keyword::Ckeyword
	{
	public:
		Cinsteadof();
		int my_init(void *p=nullptr);
	};
}

using namespace n_insteadof;

#endif
