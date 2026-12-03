#ifndef OBJECT_H
#define OBJECT_H

// Minimal Object stub for ai/path-class/validation.  Not product code: links
// the real src/path workers without the full iwant object universe.
#include <iostream>
#include <string>
#include <cstdio>
#include <cstring>
#include <cstdlib>

using std::string;

namespace n_object {

	class Object
	{
	public:
		string name;
		string alias;
	public:
		Object();
		virtual ~Object();
		virtual int my_init(void *p = nullptr);
		virtual size_t my_size();
	};

}

using namespace n_object;

#endif
