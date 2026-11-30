#ifndef USING_H
#define USING_H

#include "keyword.h"

namespace n_using {
	class Cusing :public n_keyword::Ckeyword
	{
	public:
		Cusing();
		int my_init(void *p=nullptr);
	};
}

using namespace n_using;

#endif
