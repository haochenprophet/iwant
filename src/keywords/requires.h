#ifndef REQUIRES_H
#define REQUIRES_H

#include "keyword.h"

namespace n_requires {
	class Crequires :public n_keyword::Ckeyword
	{
	public:
		Crequires();
		int my_init(void *p=nullptr);
	};
}

using namespace n_requires;

#endif
