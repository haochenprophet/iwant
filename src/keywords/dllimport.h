#ifndef DLLIMPORT_H
#define DLLIMPORT_H

#include "keyword.h"

namespace n_dllimport {
	class Cdllimport :public n_keyword::Ckeyword
	{
	public:
		Cdllimport();
		int my_init(void *p=nullptr);
	};
}

using namespace n_dllimport;

#endif
