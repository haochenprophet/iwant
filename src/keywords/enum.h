#ifndef ENUM_H
#define ENUM_H

#include "keyword.h"

namespace n_enum {
	class Cenum :public n_keyword::Ckeyword
	{
	public:
		Cenum();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_enum;

#endif
