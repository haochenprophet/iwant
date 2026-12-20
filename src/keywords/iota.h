#ifndef IOTA_H
#define IOTA_H

#include "keyword.h"

namespace n_iota {
	class Ciota :public n_keyword::Ckeyword
	{
	public:
		Ciota();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_iota;

#endif
