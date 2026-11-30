#ifndef PUBLIC_H
#define PUBLIC_H

#include "keyword.h"

namespace n_public {
	class Cpublic :public n_keyword::Ckeyword
	{
	public:
		Cpublic();
		int my_init(void *p=nullptr);
	};
}

using namespace n_public;

#endif
