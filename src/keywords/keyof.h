#ifndef KEYOF_H
#define KEYOF_H

#include "keyword.h"

namespace n_keyof {
	class Ckeyof :public n_keyword::Ckeyword
	{
	public:
		Ckeyof();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_keyof;

#endif
