#ifndef FRIEND_H
#define FRIEND_H

#include "keyword.h"

namespace n_friend {
	class Cfriend :public n_keyword::Ckeyword
	{
	public:
		Cfriend();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_friend;

#endif
