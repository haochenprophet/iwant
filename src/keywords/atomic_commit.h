#ifndef ATOMIC_COMMIT_H
#define ATOMIC_COMMIT_H

#include "keyword.h"

namespace n_atomic_commit {
	class Catomic_commit :public n_keyword::Ckeyword
	{
	public:
		Catomic_commit();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_atomic_commit;

#endif
