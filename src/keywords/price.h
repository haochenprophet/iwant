#ifndef PRICE_H
#define PRICE_H

#include "keyword.h"

namespace n_price {
	class Cprice :public n_keyword::Ckeyword
	{
	public:
		Cprice();
		int my_init(void *p=nullptr);
	};
}

using namespace n_price;

#endif
