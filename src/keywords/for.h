#ifndef FOR_H
#define FOR_H

#include "keyword.h"

namespace n_for {
	class Cfor :public n_keyword::Ckeyword
	{
	public:
		Cfor();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_for;

#endif
