#ifndef OR_H
#define OR_H

#include "keyword.h"

namespace n_or {
	class Cor :public n_keyword::Ckeyword
	{
	public:
		Cor();
		int my_init(void *p=nullptr);
	};
}

using namespace n_or;

#endif
