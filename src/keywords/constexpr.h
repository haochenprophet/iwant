#ifndef CONSTEXPR_H
#define CONSTEXPR_H

#include "keyword.h"

namespace n_constexpr {
	class Cconstexpr :public n_keyword::Ckeyword
	{
	public:
		Cconstexpr();
		int my_init(void *p=nullptr);
	};
}

using namespace n_constexpr;

#endif
