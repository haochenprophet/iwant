#ifndef SELECTANY_H
#define SELECTANY_H

#include "keyword.h"

namespace n_selectany {
	class Cselectany :public n_keyword::Ckeyword
	{
	public:
		Cselectany();
		int my_init(void *p=nullptr);
	};
}

using namespace n_selectany;

#endif
