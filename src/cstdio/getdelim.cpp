#include "getdelim.h"
#include <stdarg.h>
#include <stdlib.h>
#include <errno.h>
#include <stdint.h>

int Cgetdelim::my_init(void *p)
{
	this->name = "Cgetdelim";
	this->alias = "getdelim";
	return 0;
}

Cgetdelim::Cgetdelim()
{
	this->my_init();
}

Cgetdelim::~Cgetdelim()
{

}

long long Cgetdelim::getdelim_c(char** lineptr, size_t* n, int delim, FILE* stream)
{
	char* line;
	size_t cap;
	size_t len = 0;
	int ch = EOF;
	bool owned = false;

	if (lineptr == nullptr || n == nullptr || stream == nullptr)
	{
		errno = EINVAL;
		return -1;
	}
	line = *lineptr;
	cap = *n;
	if (line == nullptr || cap == 0)
	{
		cap = 128;
		line = (char*)malloc(cap);
		if (line == nullptr)
		{
			errno = ENOMEM;
			return -1;
		}
		owned = true;
	}
	for (;;)
	{
		ch = fgetc(stream);
		if (ch == EOF) break;
		if (len + 1 >= cap)
		{
			char* grown;
			size_t ncap;

			if (cap > SIZE_MAX / 2)
			{
				errno = ENOMEM;
				if (owned) free(line);
				return -1;
			}
			ncap = cap * 2;
			grown = (char*)realloc(line, ncap);
			if (grown == nullptr)
			{
				int saved = errno;

				if (owned) free(line);
				errno = saved ? saved : ENOMEM;
				return -1;
			}
			line = grown;
			cap = ncap;
		}
		line[len++] = (char)ch;
		if (ch == delim) break;
	}
	if (len == 0 && ch == EOF)
	{
		/* POSIX/glibc: a caller-supplied buffer stays owned by the caller.  If
		   this call allocated the buffer, release it and report no buffer. */
		if (owned)
		{
			free(line);
			*lineptr = nullptr;
			*n = 0;
		}
		if (ferror(stream))
		{
			if (errno == 0) errno = EIO;
			return -1;
		}
		return -1;
	}
	line[len] = '\0';
	*lineptr = line;
	*n = cap;
	return (long long)len;
}

#ifndef GETDELIM_TEST
#define GETDELIM_TEST 0//1
#endif

#if GETDELIM_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "GETDELIM_TEST\n\n";

	return 0;
}
#endif
