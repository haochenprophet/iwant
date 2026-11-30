#ifndef ISSET_H
#define ISSET_H

#include "keyword.h"

namespace n_isset {
	class Cisset :public n_keyword::Ckeyword
	{
	public:
		Cisset();
		int my_init(void *p=nullptr);
	};
}

using namespace n_isset;

#endif
