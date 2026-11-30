#ifndef DECLARE_H
#define DECLARE_H

#include "keyword.h"

namespace n_declare {
	class Cdeclare :public n_keyword::Ckeyword
	{
	public:
		Cdeclare();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_declare;

#endif
