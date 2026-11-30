#ifndef NOEXCEPT_H
#define NOEXCEPT_H

#include "keyword.h"

namespace n_noexcept {
	class Cnoexcept :public n_keyword::Ckeyword
	{
	public:
		Cnoexcept();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_noexcept;

#endif
