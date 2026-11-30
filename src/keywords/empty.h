#ifndef EMPTY_H
#define EMPTY_H

#include "keyword.h"

namespace n_empty {
	class Cempty :public n_keyword::Ckeyword
	{
	public:
		Cempty();
		int my_init(void *p=nullptr);
	};
}

using namespace n_empty;

#endif
