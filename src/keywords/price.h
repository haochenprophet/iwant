#ifndef PRICE_H
#define PRICE_H

#include "keyword.h"

namespace n_price {
	class Cprice :public n_keyword::Ckeyword
	{
	public:
		Cprice();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_price;

#endif
