#ifndef LIBC_BINDINGS_H
#define LIBC_BINDINGS_H

#include "libc_registry.h"

namespace n_libc {

	//Implemented by libc_native.cpp (hand-written/core bindings) and
	//libc_auto.cpp (generated wrapper bindings).  libc_register_all composes
	//them in a stable order so overload ties stay deterministic.
	void libc_register_native(ClibcRegistry &reg);
	void libc_register_auto(ClibcRegistry &reg);
	void libc_register_all(ClibcRegistry &reg);

}

using namespace n_libc;

#endif
