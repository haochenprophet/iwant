#include "getdelim.h"
#include <stdarg.h>
#include <stdlib.h>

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
	int ch;

	if (lineptr == nullptr || n == nullptr || stream == nullptr) return -1;
	line = *lineptr;
	cap = *n;
	if (line == nullptr || cap == 0)
	{
		cap = 128;
		line = (char*)malloc(cap);
		if (line == nullptr) return -1;
	}
	while (true)
	{
		ch = fgetc(stream);
		if (ch == EOF) break;
		if (len + 1 >= cap)
		{
			char* grown;
			size_t ncap = cap * 2;

			grown = (char*)realloc(line, ncap);
			if (grown == nullptr) { free(line); return -1; }
			line = grown;
			cap = ncap;
		}
		line[len++] = (char)ch;
		if (ch == delim) break;
	}
	if (len == 0 && ch == EOF) { free(line); *lineptr = nullptr; *n = 0; return -1; }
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
