#ifndef FINAL_H
#define FINAL_H

#include "keyword.h"

namespace n_final {
	class Cfinal :public n_keyword::Ckeyword
	{
	public:
		Cfinal();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_final;

#endif
