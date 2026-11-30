#ifndef ENUM_H
#define ENUM_H

#include "keyword.h"

namespace n_enum {
	class Cenum :public n_keyword::Ckeyword
	{
	public:
		Cenum();
		int my_init(void *p=nullptr);
	};
}

using namespace n_enum;

#endif
