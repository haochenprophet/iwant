#ifndef ATOMIC_NOEXCEPT_H
#define ATOMIC_NOEXCEPT_H

#include "keyword.h"

namespace n_atomic_noexcept {
	class Catomic_noexcept :public n_keyword::Ckeyword
	{
	public:
		Catomic_noexcept();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_atomic_noexcept;

#endif
