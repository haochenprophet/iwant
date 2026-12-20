#ifndef RECORD_H
#define RECORD_H

#include "keyword.h"

namespace n_record {
	class Crecord :public n_keyword::Ckeyword
	{
	public:
		Crecord();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_record;

#endif
