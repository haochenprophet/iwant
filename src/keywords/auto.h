#ifndef AUTO_H
#define AUTO_H

#include "keyword.h"

namespace n_auto {
	class Cauto :public n_keyword::Ckeyword
	{
	public:
		Cauto();
		int my_init(void *p=nullptr);
	};
}

using namespace n_auto;

#endif
