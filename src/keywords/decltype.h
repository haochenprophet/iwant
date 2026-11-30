#ifndef DECLTYPE_H
#define DECLTYPE_H

#include "keyword.h"

namespace n_decltype {
	class Cdecltype :public n_keyword::Ckeyword
	{
	public:
		Cdecltype();
		int my_init(void *p=nullptr);
	};
}

using namespace n_decltype;

#endif
